#pragma once
// 有状态元件（RAM / ROM / Flash / Video）的共享实现：两套引擎都通过这里求值，
// 端口布局、属性解析与参考 Logisim 的 RamAppearance / Ram / Rom / Video 一一对应。
#include <QImage>
#include <QPair>
#include <QStringList>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <memory>
#include "logic/memory/MemContents.h"

namespace Stateful {

bool handles(const QString& type);          // ram / rom / flash / video
bool isMemory(const QString& type);         // ram / rom / flash
bool isPersistent(const QVariantMap& comp); // 内容写入电路文件：ROM、Flash、非易失 RAM

// ---- 配置与布局（定义类与求值共用）----
struct MemCfg {
    QString type;
    int addrBits = 8, dataBits = 8;
    int lines = 1;               // 单/双/四/八
    bool lineEnables = false;    // 默认按字节使能（参考默认 USEBYTEENABLES）
    bool byteEnableBus = false;  // 仅数据 >8 位且同步触发时生效
    QString trigger = "rising";
    bool controlled = false;
    bool clearPin = false;
    bool asyncRead = false;
    bool readRaw = true;
    bool misaligned = false;
    bool nonvolatile = false;
    bool isRom() const { return type == "rom"; }
    bool sync() const { return trigger == "rising" || trigger == "falling"; }
};
MemCfg memCfg(const QVariantMap& c);

struct MemLayout {
    int nDout = 1, nDin = 0, nOE = 0, nWE = 0, nClk = 0, nLE = 0, nBE = 0, nClr = 0;
    // 输入端口索引（不含数据输出口）
    int iAddr = 0, iDin = -1, iOE = -1, iWE = -1, iClk = -1, iLE = -1, iBE = -1, iClr = -1;
    int nInputs = 1;
    int w = 240, h = 160;       // 已按 20 取整的外框尺寸
    int ctrlHeight = 60;
};
MemLayout memLayout(const MemCfg& cfg);
// 端口相对元件中心的位置；返回 {x,y}
QPair<int,int> memInPos(const MemCfg& cfg, const MemLayout& L, int inputIndex);
QPair<int,int> memOutPos(const MemCfg& cfg, const MemLayout& L, int lineIndex);

struct VideoCfg {
    QString color = "888 RGB (24 bit)";
    QString reset = "Asynchronous";
    QString cursor = "Blinking Dot";
    int width = 128, height = 128, scale = 2;
};
VideoCfg videoCfg(const QVariantMap& c);
int videoPixelBits(const QString& colorModel);
int videoXBits(const VideoCfg& v);
int videoYBits(const VideoCfg& v);
void videoBox(const VideoCfg& v, int* w, int* h);   // 外框(取整到 20)
QStringList videoColorModels();

// 约束并回填派生字段（bitWidth、boxW、boxH、memKey 之外的）
void normalize(QVariantMap& c);
void applyDefaults(QVariantMap& c);
// 改动后会改变端口/外框的属性键
bool isStructuralKey(const QString& key);

// ---- 求值 ----
// inputs 中未连线的端口应为全 'Z'（引擎负责）。返回各输出端口值（Video 无输出）。
QVector<QString> propagate(const QString& stateKey, const QVariantMap& raw,
                           const QVector<QString>& inputs);

// ---- 内容与状态访问 ----
std::shared_ptr<Mem::MemContents> contentsFor(const QString& memKey, const QVariantMap& raw);
std::shared_ptr<Mem::MemContents> existingContents(const QString& memKey);
void forgetAll();                    // 丢弃所有内容与状态（载入新电路时）
void resetState(bool clearVolatile); // 仿真复位：重置时钟状态、易失 RAM 清零、视频清屏
QString dumpRaw(const QString& memKey);
qint64 currentAddress(const QString& stateKey);
quint64 revision();                  // 任何内容/画面变化都会递增，供界面判断是否重绘
QImage videoImage(const QString& memKey);
struct VideoCursor { int x = -1, y = -1; QString color; };
VideoCursor videoCursor(const QString& memKey, const QVariantMap& raw);

} // namespace Stateful
