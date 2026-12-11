#pragma once
// 时序/存储类元件共享的纯函数工具：值串解析、稀疏存储内容、时钟沿判定、
// Logisim 兼容的 hex 内容编解码。语义对齐项目“参考”目录（Logisim-evolution），
// 由 ram / rom / flash / video / buzzer 的 C++ 定义与引擎共同复用。

#include <QString>
#include <QVariantMap>
#include <QVariantList>

namespace SeqUtil {

// 值串是否全定义（不含 Z / E）
bool defined(const QString& bits);

// 值串是否含错误位 E
bool erroneous(const QString& bits);

// 值串转无符号整数：非全定义返回 0 并置 ok=false（对齐 Value.toLongValue）
qulonglong value(const QString& bits, bool* ok = nullptr);

// 整数转指定位宽二进制串：右对齐，高位截断
QString bits(qulonglong v, int width);

// ---- 稀疏存储内容：data 为 QVariantMap（十进制地址字符串 → qlonglong 值）----
// 语义对齐 MemContents：未写入地址读 0；写入 0 也可保留条目（供 hex 编辑器显示）。
qlonglong memGet(const QVariantMap& data, qulonglong addr, qlonglong mask);
void memSet(QVariantMap& data, qulonglong addr, qlonglong value);
bool memEmpty(const QVariantMap& data);
void memClear(QVariantMap& data);

// ---- Logisim 兼容的存储内容编解码 ----
// encodeContents 输出 "v2.0 raw"（行程编码十六进制字），对应 HexFile.saveToString；
// decodeContents 同时接受 v2.0 raw / v3.0 hex words plain / v3.0 hex words addressed，
// 对应 HexFile.parseFromCircFile 与 HexFile.open 的文本格式族。
QString encodeContents(const QVariantMap& data);
QVariantMap decodeContents(const QString& text);

// 从文本自动识别格式并解析；失败返回空 map 且 ok=false。
QVariantMap parseHexWords(const QString& text, bool* ok = nullptr);

// ---- 时钟沿判定（对齐 ClockState.updateClock 与 Video.tick）----
// now 为当前时钟值串（1 位）；lastClk 为 ""（未上电）/"0"/"1"；
// trigger 为 rising / falling / high / low；返回是否触发，并更新 lastClk。
// firstIsEdge 决定"未上电首次见到时钟"是否计为上升沿：
// RAM/Flash 的 ClockState 首次不触发（false），Video.tick 首次即触发（true）。
bool clockTick(const QString& nowBits, QString& lastClk, const QString& trigger,
               bool firstIsEdge = false);

// 显示尺寸标签（对齐 Mem.getSizeLabel）：如 256、64K、16M
QString sizeLabel(int addrBits);

} // namespace SeqUtil
