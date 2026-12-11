#pragma once
// 存储类元件（RAM / ROM / Flash）共享的属性、端口几何与行为实现。
// 语义逐条对齐项目“参考”目录（Logisim-evolution 的 Ram.java / Rom.java /
// RamAppearance.java / RamAttributes.java），包括端口次序、控制高度、
// 读写触发与三态输出规则。本头文件只被 builtin 的 .cpp 包含，不参与工厂扫描。

#include "components/ComponentDefinition.h"
#include "logic/SequentialUtil.h"

namespace MemBase {

// ---- 属性回退值：旧文件/新建实例缺失属性时按参考默认值补齐 ----
inline int addrWidth(const QVariantMap& c) { return qBound(2, c.value("addrWidth").toInt(), 24); }
inline int dataWidth(const QVariantMap& c) { return qBound(1, c.value("dataWidth").toInt(), 32); }
inline QString trigger(const QVariantMap& c) {
    const QString t = c.value("trigger").toString();
    return (t == "falling" || t == "high" || t == "low") ? t : QString("rising");
}
inline QString enables(const QVariantMap& c) {
    const QString e = c.value("enables").toString();
    return e == "line" ? QString("line") : QString("byte");
}
inline QString ramType(const QVariantMap& c) {
    const QString t = c.value("ramType").toString();
    return t == "nonvolatile" ? QString("nonvolatile") : QString("volatile");
}
inline bool clearPin(const QVariantMap& c) { return c.value("clearPin").toBool(); }
inline QString databus(const QVariantMap& c) {
    const QString d = c.value("databus").toString();
    return (d == "bidir" || d == "bibusControlled") ? d : QString("bibus");
}
inline bool asyncRead(const QVariantMap& c) { return c.value("asyncRead").toBool(); }
inline QString readbehav(const QVariantMap& c) {
    const QString r = c.value("readbehav").toString();
    // 参考实现默认 READAFTERWRITE（"raw"），另一选项 WRITEAFTERREAD（"war"）
    return r == "war" ? QString("war") : QString("raw");
}
inline QString lineSize(const QVariantMap& c) {
    const QString l = c.value("lineSize").toString();
    return (l == "dual" || l == "quad" || l == "octo") ? l : QString("single");
}
inline bool allowMisaligned(const QVariantMap& c) { return c.value("allowMisaligned").toBool(); }
inline bool byteEnablesEnabled(const QVariantMap& c) {
    return c.value("byteenables").toString() == "byteEnables";
}

// ---- 端口数量（对齐 RamAppearance.getNr*Ports）----
inline bool isSeparate(const QVariantMap& c) {
    // 参考实现：bus == null || BUS_SEP || BUS_SEP_CONTROLLED 视为分离总线
    const QString d = c.value("databus").toString();
    return d.isEmpty() || d == "bibus" || d == "bibusControlled";
}
inline bool hasControlledOutput(const QVariantMap& c) {
    // bibusControlled：OE 关闭时输出置高阻而非保持
    return databus(c) == "bibusControlled";
}
inline int nrDataOutPorts(const QVariantMap& c) {
    // RAM 恒有 ENABLES_ATTR；line 模式按 lineSize 折算，其余为 1
    if (enables(c) == "line") {
        const QString l = lineSize(c);
        if (l == "dual") return 2;
        if (l == "quad") return 4;
        if (l == "octo") return 8;
    }
    return 1;
}
inline int nrDataInPorts(const QVariantMap& c) {
    // 分离总线才有独立数据输入；统一（bidir）总线数据输入复用数据输出端口
    if (!isSeparate(c)) return 0;
    return nrDataOutPorts(c);
}
inline int nrOEPorts(const QVariantMap& c) {
    // 非分离总线或字节使能模式提供 OE；线使能 + 分离总线无 OE
    return (!isSeparate(c) || enables(c) == "byte") ? 1 : 0;
}
inline int nrWEPorts(const QVariantMap& c) { return 1; }
inline bool synchronous(const QVariantMap& c) {
    const QString t = trigger(c);
    return t == "rising" || t == "falling";
}
inline int nrClkPorts(const QVariantMap& c) {
    // 参考实现：异步触发且字节使能模式无 CLK，其余有
    if (!synchronous(c) && enables(c) == "byte") return 0;
    return 1;
}
inline int nrLEPorts(const QVariantMap& c) {
    // 线使能模式按 lineSize 提供 LE 端口
    if (enables(c) != "line") return 0;
    return nrDataOutPorts(c);
}
inline int nrBEPorts(const QVariantMap& c) {
    // 字节使能 + 使能属性开启 + 同步触发时按数据位宽折算字节数
    if (enables(c) != "byte") return 0;
    if (!byteEnablesEnabled(c)) return 0;
    if (!synchronous(c)) return 0;
    const int bits = dataWidth(c);
    return (bits < 9) ? 0 : (bits + 7) >> 3;
}
inline int nrClrPorts(const QVariantMap& c) { return clearPin(c) ? 1 : 0; }

// ---- 几何（对齐 RamAppearance.getControlHeight / getBounds）----
inline int controlHeight(const QVariantMap& c) {
    int result = 60;
    if (enables(c) == "line") {
        // 进化外观线使能 +30，再加各 LE 端口的 10px 行高
        result += 30;
        result += nrLEPorts(c) * 10;
    } else {
        // 含触发属性：+20，同步触发再加 10，字节使能按数量加行高
        result += 20;
        if (synchronous(c)) result += 10;
        result += nrBEPorts(c) * 10;
    }
    return result;
}
inline int bodyWidth(const QVariantMap& c) {
    // 进化外观：符号宽 200 + 分离总线 40 / 统一总线 50
    return 200 + (isSeparate(c) ? 40 : 50);
}
inline int bodyHeight(const QVariantMap& c) {
    // 数据块高度按位宽折算，上限 160，且不小于 (nrLE+1)*10
    const int dataBlockHeight = dataWidth(c) * 20;
    const int len = qMax(qMin(dataBlockHeight, 160), (nrLEPorts(c) + 1) * 10);
    return controlHeight(c) + len;
}

// ---- 端口构造：把参考实现的边界坐标换算成中心相对坐标 ----
// 参考实现端口在边界坐标系（左上角为原点）；本项目元件端口相对中心，
// 换算公式：cx = x - W/2，cy = y - H/2。
inline QVariantMap makePort(int index, double boundsX, double boundsY, int bodyW, int bodyH,
                            int bits, bool output = false) {
    return QVariantMap{
        {"index", index},
        {"x", boundsX - bodyW / 2.0},
        {"y", boundsY - bodyH / 2.0},
        {"bitWidth", bits}};
}

// ---- 默认属性填充：只补缺失键，不覆盖已存状态（存储内容等）----
inline void fillCommonDefaults(QVariantMap& c) {
    if (!c.contains("addrWidth")) c["addrWidth"] = 8;
    if (!c.contains("dataWidth")) c["dataWidth"] = 8;
    if (!c.contains("data")) c["data"] = QVariantMap();
    if (!c.contains("curAddr")) c["curAddr"] = 0;
}

// ---- 时钟沿记忆：lastClk 保存于状态，首次见到时钟不触发（对齐 ClockState）----
inline bool ramClockTick(const QVariantMap& c, const QString& clkBits, QString& lastClk) {
    // RAM/Flash 的时钟沿：首次不触发（firstIsEdge=false）
    return SeqUtil::clockTick(clkBits, lastClk, trigger(c), false);
}

// ---- 输入端口布局：inputPorts 列表下标与属性联动 ----
struct PortLayout {
    int addr = 0;      // 地址端口
    int dinBase = 0;   // 数据输入首端口
    int dinCount = 0;  // 数据输入端口数
    int oe = -1;       // 输出使能
    int we = -1;       // 写使能
    int clk = -1;      // 时钟
    int leBase = -1;   // 线使能首端口
    int leCount = 0;
    int beBase = -1;   // 字节使能首端口
    int beCount = 0;
    int clr = -1;      // 清零引脚
    int count = 0;     // 输入端口总数
};
inline PortLayout layout(const QVariantMap& c) {
    PortLayout L;
    int idx = 0;
    // 地址
    L.addr = idx++;
    // 数据输入：分离总线的 Din 与统一（bidir）总线的写数据端都是数据输入组
    L.dinCount = nrDataOutPorts(c);
    L.dinBase = idx; idx += L.dinCount;
    // OE（存在时）
    if (nrOEPorts(c) > 0) { L.oe = idx++; }
    // WE
    if (nrWEPorts(c) > 0) { L.we = idx++; }
    // CLK（存在时）
    if (nrClkPorts(c) > 0) { L.clk = idx++; }
    // LE 组
    L.leCount = nrLEPorts(c);
    if (L.leCount > 0) { L.leBase = idx; idx += L.leCount; }
    // BE 组
    L.beCount = nrBEPorts(c);
    if (L.beCount > 0) { L.beBase = idx; idx += L.beCount; }
    // CLR（存在时）
    if (nrClrPorts(c) > 0) { L.clr = idx++; }
    // 总数
    L.count = idx;
    return L;
}

// 输入端口值安全读取：越界按全 0
inline QString in(const QVector<QString>& inputs, int idx, int bits) {
    if (idx < 0 || idx >= inputs.size()) return QString(bits, '0');
    return inputs[idx];
}

// 输出保持：把元件当前 outputPorts 复制为新输出（参考实现"不调用 setValue"语义）
inline void holdOutputs(const QVariantMap& state, QVector<QString>& outputs, int count) {
    // 取当前输出值列表
    const QVariantList cur = state.value("outputPorts").toList();
    // 逐端口取旧值
    for (int i = 0; i < count; ++i) {
        // 旧值缺失按全 0
        QString s = i < cur.size() ? cur[i].toString() : QString();
        if (s.isEmpty()) s = QString(dataWidth(state), '0');
        // 追加
        outputs.append(s);
    }
}

// ---- RAM/Flash 时序计算主体（对齐 Ram.propagate）----
// state 为元件 map 副本；inputs 按布局次序；outputs 按数据输出端口数填充。
// 返回状态是否变化（data / lastClk / curAddr 任一更新）。
inline bool memSequential(QVariantMap& state, const QVector<QString>& inputs,
                          QVector<QString>& outputs) {
    // 属性快照
    const QVariantMap c = state;
    // 端口布局
    const PortLayout L = layout(c);
    // 数据位宽与掩码
    const int dw = dataWidth(c);
    const qlonglong mask = (dw >= 63) ? ~qlonglong(0) : ((qlonglong(1) << dw) - 1);
    // 存储内容
    QVariantMap data = state.value("data").toMap();
    // 时钟沿记忆
    QString lastClk = state.value("lastClk").toString();
    // 当前显示地址
    qlonglong curAddr = state.value("curAddr").toLongLong();
    // 状态变化标记
    bool stateChanged = false;
    // 数据输出端口数
    const int nrOut = nrDataOutPorts(c);

    // 第一步：清零引脚（对齐 Ram.propagate 开头的 clear 检查）
    if (clearPin(c)) {
        // 清零输入为 1 时清空全部内容
        if (in(inputs, L.clr, 1) == "1") {
            // 清空存储
            data.clear();
            // 输出：分离总线输出已知 0，统一总线输出高阻
            for (int i = 0; i < nrOut; ++i)
                outputs.append(isSeparate(c) ? QString(dw, '0') : QString(dw, 'Z'));
            // 回写状态
            state["data"] = data;
            state["lastClk"] = lastClk;
            state["curAddr"] = curAddr;
            // 状态变化
            return true;
        }
    }

    // 第二步：取地址并更新当前地址（对齐 setCurrent / scrollToShow）
    const QString addrBits = in(inputs, L.addr, addrWidth(c));
    const bool addrError = SeqUtil::erroneous(addrBits);
    const bool goodAddr = SeqUtil::defined(addrBits);
    const qlonglong addr = qlonglong(SeqUtil::value(addrBits));
    if (goodAddr && addr >= 0 && addr != curAddr) {
        // 记录当前地址
        curAddr = addr;
        // 状态变化
        stateChanged = true;
    }

    // 两种使能行为分支
    if (enables(c) == "line") {
        // ---- 线使能行为（对齐 propagateLineEnables）----
        const int dataLines = qMax(1, nrLEPorts(c));
        // 地址未按行对齐时是否报错
        const bool misaligned = goodAddr && (addr % dataLines) != 0;
        const bool misalignError = misaligned && !allowMisaligned(c);
        // 写入
        const bool triggered = ramClockTick(c, in(inputs, L.clk, 1), lastClk);
        const bool writeEnabled = triggered && in(inputs, L.we, 1) == "1";
        if (writeEnabled && goodAddr && addr >= 0 && !misalignError) {
            // 逐行写入
            for (int i = 0; i < dataLines; ++i) {
                // 多行时各行使能独立
                if (dataLines > 1 && in(inputs, L.leBase + i, 1) != "1") continue;
                // 数据输入值
                const qlonglong dv = qlonglong(SeqUtil::value(in(inputs, L.dinBase + i, dw)));
                // 写入存储
                SeqUtil::memSet(data, qulonglong(addr + i), dv & mask);
                // 状态变化
                stateChanged = true;
            }
        }
        // 读取
        const bool outputEnabled = isSeparate(c) || in(inputs, L.oe, 1) != "0";
        if (outputEnabled && goodAddr && addr >= 0 && !misalignError) {
            // 逐行输出存储值
            for (int i = 0; i < dataLines; ++i)
                outputs.append(SeqUtil::bits(qulonglong(SeqUtil::memGet(data, qulonglong(addr + i), mask)), dw));
        } else if (outputEnabled && (addrError || (goodAddr && addr >= 0 && misalignError))) {
            // 地址错误或未对齐：全部输出 E
            for (int i = 0; i < dataLines; ++i) outputs.append(QString(dw, 'E'));
        } else {
            // 其余输出高阻
            for (int i = 0; i < dataLines; ++i) outputs.append(QString(dw, 'Z'));
        }
    } else {
        // ---- 字节使能行为（对齐 propagateByteEnables）----
        const bool separate = isSeparate(c);
        // 写使能与触发
        const QString trig = trigger(c);
        const bool async = (trig == "high" || trig == "low");
        // 写数据当前值（OE 关闭且分离总线保持时的 oldMem 参考当前地址旧值）
        qlonglong oldMem = SeqUtil::memGet(data, qulonglong(qMax<qlonglong>(curAddr, 0)), mask);
        qlonglong newMem = oldMem;
        // 边沿触发判定
        const bool edge = !async && ramClockTick(c, in(inputs, L.clk, 1), lastClk);
        // 异步写使能电平
        const QString weBits = in(inputs, L.we, 1);
        const bool weAsync = (trig == "high" && weBits == "1") || (trig == "low" && weBits == "0");
        // 是否真正触发写
        const bool weTriggered = (async && weAsync) || (edge && weBits == "1");
        if (goodAddr && addr >= 0 && weTriggered) {
            // 写入数据值
            qlonglong dataIn = qlonglong(SeqUtil::value(in(inputs, L.dinBase, dw)));
            // 字节使能模式按字节合并
            if (L.beCount == 0) {
                // 整字写入
                newMem = dataIn & mask;
            } else {
                // 以当前值为基，按使能字节合并
                newMem = oldMem;
                for (int i = 0; i < L.beCount; ++i) {
                    // 字节掩码
                    const qlonglong bmask = qlonglong(0xFFULL << (i * 8));
                    // 使能为 1 才写入该字节
                    if (in(inputs, L.beBase + i, 1) == "1") {
                        // 清除旧字节，写入新字节
                        newMem = (newMem & ~bmask) | (dataIn & bmask);
                    }
                }
                // 掩码截断
                newMem &= mask;
            }
            // 写入存储
            SeqUtil::memSet(data, qulonglong(addr), newMem);
            // 状态变化
            stateChanged = true;
        }
        // 读取
        const QString oeBits = in(inputs, L.oe, 1);
        const bool outputNotEnabled = (oeBits == "0");
        if (outputNotEnabled) {
            // 非分离总线或受控输出：置高阻；分离普通总线：保持上一输出
            if (!separate || hasControlledOutput(c)) {
                for (int i = 0; i < nrOut; ++i) outputs.append(QString(dw, 'Z'));
            } else {
                holdOutputs(state, outputs, nrOut);
            }
        } else if (addrError) {
            // 地址含错误位：输出 E
            for (int i = 0; i < nrOut; ++i) outputs.append(QString(dw, 'E'));
        } else if (!goodAddr || addr < 0) {
            // 地址无效：输出高阻
            for (int i = 0; i < nrOut; ++i) outputs.append(QString(dw, 'Z'));
        } else {
            // 异步读或边沿读
            const bool isAsyncRead = async || asyncRead(c);
            if (isAsyncRead) {
                // 异步读：输出最新写入值
                for (int i = 0; i < nrOut; ++i)
                    outputs.append(SeqUtil::bits(qulonglong(newMem), dw));
            } else if (edge) {
                // 边沿读：按读行为输出新值或旧值
                const bool raw = readbehav(c) == "raw";
                const qlonglong rv = raw ? newMem : oldMem;
                for (int i = 0; i < nrOut; ++i) outputs.append(SeqUtil::bits(qulonglong(rv), dw));
            } else {
                // 无边沿：保持上一输出
                holdOutputs(state, outputs, nrOut);
            }
        }
    }

    // 回写状态
    if (stateChanged) {
        state["data"] = data;
        state["curAddr"] = curAddr;
    }
    // 时钟沿记忆无论是否触发都更新
    state["lastClk"] = lastClk;
    // 状态变化标记（lastClk 更新也算状态变化，保证写回）
    if (!stateChanged) stateChanged = (lastClk != state.value("lastClk").toString() || data != state.value("data").toMap() || curAddr != state.value("curAddr").toLongLong());
    // 返回状态变化
    return stateChanged;
}

} // namespace MemBase
