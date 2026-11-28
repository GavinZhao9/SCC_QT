#include "SelfTest.h"

#include "automation/AutomationProtocol.h"
#include "CheckSum.h"
#include "Hex.h"
#include "PortConfig.h"
#include "PortParams.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QString>

#include <cstdio>

namespace scc {
namespace {

int g_total = 0;
int g_failed = 0;

void check(bool cond, const QString& what, bool verbose)
{
    ++g_total;
    if (!cond) {
        ++g_failed;
        std::printf("[FAIL] %s\n", what.toUtf8().constData());
    } else if (verbose) {
        std::printf("[ ok ] %s\n", what.toUtf8().constData());
    }
}

void testHexRoundTrip(bool verbose)
{
    for (int n = 1; n <= 32; ++n) {
        QByteArray probe(n, '\0');
        for (int i = 0; i < n; ++i)
            probe[i] = char((i * 37 + n * 11) & 0xFF);

        const QString text = toHexText(probe);
        bool ok = false;
        const QByteArray back = parseHex(text, &ok);
        check(ok && back == probe, QStringLiteral("hex 往返 n=%1").arg(n), verbose);
    }

    // 4096 字节边界（原版这里会栈溢出）
    QByteArray big(4096, '\0');
    for (int i = 0; i < big.size(); ++i)
        big[i] = char(i & 0xFF);
    const QString bigText = toHexText(big);
    bool ok = false;
    const QByteArray bigBack = parseHex(bigText, &ok);
    check(ok && bigBack == big, QStringLiteral("hex 4096 字节往返"), verbose);
    check(bigText.size() == 4096 * 3 - 1, QStringLiteral("hex 4096 字节文本长度"), verbose);
}

void testHexInvalid(bool verbose)
{
    struct BadCase {
        const char* text;
        const char* why;
    };
    const BadCase cases[] = {
        {"", "空串"},
        {"1", "单个字符"},
        {"11 2", "末尾半个字节"},
        {"11 22 ", "末尾多空格"},
        {"11  22", "双空格"},
        {"1G", "非十六进制字符"},
        {"11-22", "分隔符错误"},
        {"11 22 3G", "中间字节非法"},
    };
    for (const auto& c : cases) {
        QString error;
        int pos = -1;
        const bool valid = validateHexText(QString::fromUtf8(c.text), &error, &pos);
        check(!valid && !error.isEmpty(),
              QStringLiteral("拒绝非法输入：%1").arg(QString::fromUtf8(c.why)), verbose);
    }

    bool ok = true;
    parseHex(QStringLiteral("zz"), &ok);
    check(!ok, QStringLiteral("parseHex 失败时置 ok=false"), verbose);
}

void testAsciiText(bool verbose)
{
    QByteArray d;
    d.append('A');
    d.append('\0');
    d.append('B');
    d.append('\n');
    check(toAsciiText(d) == QStringLiteral("A.B."), QStringLiteral("不可打印字节显示为 ."),
          verbose);

    check(asciiToHexText(QByteArray("AB")) == QStringLiteral("41 42"),
          QStringLiteral("ASCII->HEX"), verbose);
}

void testCheckSum(bool verbose)
{
    using namespace scc::checksum;

    const QByteArray digits("123456789");

    // CRC16/MODBUS 目录值 0x4B37，原版做了字节交换
    check(ansiCrc16(digits) == 0x374B, QStringLiteral("CRC16/MODBUS 目录值"), verbose);
    // CRC16/XMODEM 目录值 0x31C3，原版做了字节交换
    check(ccittCrc16(digits) == 0xC331, QStringLiteral("CRC16/XMODEM 目录值"), verbose);
    // CRC-8 多项式 0x07 目录值 0xF4，原版取反 -> 0x0B
    check(ccittCrc8(digits) == 0x0B, QStringLiteral("CRC8/poly07 取反值"), verbose);

    QByteArray sumData;
    sumData.append(char(0x01));
    sumData.append(char(0x02));
    sumData.append(char(0x03));
    check(addSum(sumData) == 6, QStringLiteral("累加和 01+02+03=6"), verbose);

    // 已知 MODBUS 帧：01 03 00 00 00 0A -> 追加 C5 CD
    QByteArray req;
    req.append(char(0x01));
    req.append(char(0x03));
    req.append(char(0x00));
    req.append(char(0x00));
    req.append(char(0x00));
    req.append(char(0x0A));
    QByteArray frame;
    const bool okFrame = modbusFrame(req, &frame);
    check(okFrame && frame.size() == 8 && quint8(frame.at(6)) == 0xC5
              && quint8(frame.at(7)) == 0xCD,
          QStringLiteral("MODBUS 整帧 01 03 00 00 00 0A C5 CD"), verbose);

    QByteArray tooShort;
    tooShort.append(char(0x01));
    tooShort.append(char(0x03));
    QByteArray dummy;
    check(!modbusFrame(tooShort, &dummy), QStringLiteral("MODBUS 数据不足 6 字节应拒绝"),
          verbose);

    check(appendText(AddSum, sumData) == QStringLiteral(" 06"),
          QStringLiteral("累加和文本格式"), verbose);
    check(appendText(AnsiCrc16, req).size() == 6, QStringLiteral("ANSI CRC16 文本格式长度"),
          verbose);
}

void testParams(bool verbose)
{
    using namespace params;

    check(baudCount() == 23, QStringLiteral("波特率档位数量 23"), verbose);
    for (int i = 0; i < baudCount(); ++i) {
        const int rate = baudRate(i);
        check(baudIndex(rate) == i,
              QStringLiteral("波特率索引往返 %1").arg(rate), verbose);
    }
    check(baudRate(20) == 115200, QStringLiteral("索引 20 = 115200"), verbose);
    check(baudIndex(115200) == 20, QStringLiteral("115200 的索引为 20"), verbose);

    for (int i = 0; i < dataBitsCount(); ++i) {
        const int bits = dataBitsFromIndex(i);
        check(indexFromDataBits(bits) == i,
              QStringLiteral("数据位索引往返 %1").arg(bits), verbose);
    }

    for (int i = 0; i < stopBitsCount(); ++i) {
        const int dcb = stopBitsFromIndex(i);
        check(indexFromStopBits(dcb) == i,
              QStringLiteral("停止位索引往返 %1").arg(dcb), verbose);
    }

    check(rtoFromIndex(0) == 20, QStringLiteral("RTO 索引 0 = 20ms"), verbose);
    check(rtoFromIndex(14) == 300, QStringLiteral("RTO 索引 14 = 300ms"), verbose);
    check(rtoIndex(20) == 0, QStringLiteral("RTO 20ms 的索引为 0"), verbose);

    PortConfig cfg;
    cfg.baudRate = 115200;
    cfg.parity = 2;
    cfg.dataBits = 8;
    cfg.stopBits = 0;
    cfg.flowCtrl = 1;
    cfg.readIntervalTimeout = 40;

    const QString encoded = encodeConfig(cfg);
    check(encoded == QStringLiteral("115200:2:8:0:1:40"),
          QStringLiteral("配置编码 = 115200:2:8:0:1:40"), verbose);

    PortConfig decoded;
    check(decodeConfig(encoded, &decoded) && decoded == cfg,
          QStringLiteral("配置编解码往返"), verbose);

    PortConfig fallback;
    check(!decodeConfig(QStringLiteral("115200:2:8"), &fallback),
          QStringLiteral("配置字段不足应拒绝"), verbose);
    check(!decodeConfig(QStringLiteral("a:b:c:d:e:f"), &fallback),
          QStringLiteral("配置非数字应拒绝"), verbose);
}

void testAutomationProtocol(bool verbose)
{
    using namespace automation;

    QByteArray data;
    QString error;
    check(decodePayload(QStringLiteral("01 03 00 FF"), QStringLiteral("hex"), &data, &error)
              && data == QByteArray::fromHex("010300FF"),
          QStringLiteral("AI 控制 HEX 解码"), verbose);
    check(decodePayload(QStringLiteral("测试"), QStringLiteral("utf8"), &data, &error)
              && data == QStringLiteral("测试").toUtf8(),
          QStringLiteral("AI 控制 UTF-8 解码"), verbose);
    check(decodePayload(QStringLiteral("AQMA/w=="), QStringLiteral("base64"), &data, &error)
              && data == QByteArray::fromHex("010300ff"),
          QStringLiteral("AI 控制 Base64 解码"), verbose);
    check(!decodePayload(QStringLiteral("GG"), QStringLiteral("hex"), &data, &error),
          QStringLiteral("AI 控制拒绝非法 HEX"), verbose);
    check(!decodePayload(QStringLiteral("abc"), QStringLiteral("unknown"), &data, &error),
          QStringLiteral("AI 控制拒绝未知编码"), verbose);

    bool ok = false;
    check(comNumber(QStringLiteral("COM12"), &ok) == 12 && ok,
          QStringLiteral("AI 控制解析 COM12"), verbose);
    check(comNumber(QStringLiteral("3"), &ok) == 3 && ok,
          QStringLiteral("AI 控制解析数字串口"), verbose);
    check(!comNumber(QStringLiteral("COM0"), &ok) && !ok,
          QStringLiteral("AI 控制拒绝 COM0"), verbose);

    check(profileKey(QStringLiteral("default")) != profileKey(QStringLiteral("dev")),
          QStringLiteral("AI 控制 profile 隔离"), verbose);
    check(serverName(QStringLiteral("dev")).contains(profileKey(QStringLiteral("dev"))),
          QStringLiteral("AI 控制命名管道名称"), verbose);
    const QString token1 = randomToken();
    const QString token2 = randomToken();
    check(token1.size() == 64 && token1 != token2,
          QStringLiteral("AI 控制随机会话令牌"), verbose);
    check(processAlive(QCoreApplication::applicationPid()),
          QStringLiteral("AI 控制检测当前进程存活"), verbose);
}

} // namespace

int runSelfTest(bool verbose)
{
    g_total = 0;
    g_failed = 0;

    std::printf("=== NSCC_QT 核心自测 ===\n");
    testHexRoundTrip(verbose);
    testHexInvalid(verbose);
    testAsciiText(verbose);
    testCheckSum(verbose);
    testParams(verbose);
    testAutomationProtocol(verbose);

    std::printf("=== 共 %d 项，失败 %d 项 ===\n", g_total, g_failed);
    return g_failed;
}

int runBenchmark(bool verbose)
{
    constexpr int kChunk = 4096;
    constexpr int kLoops = 200;

    QByteArray data(kChunk, '\x5A');
    for (int i = 0; i < kChunk; ++i)
        data[i] = char(i & 0xFF);

    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < kLoops; ++i) {
        const QString text = toHexText(data);
        bool ok = false;
        const QByteArray back = parseHex(text, &ok);
        if (!ok || back.size() != kChunk) {
            std::printf("[FAIL] 压测往返失败\n");
            return 1;
        }
    }
    const qint64 elapsedMs = timer.elapsed();
    const double totalMB = double(qint64(kChunk) * kLoops) / (1024.0 * 1024.0);
    const double seconds = double(elapsedMs) / 1000.0;

    std::printf("=== 十六进制格式化/解析压测 ===\n");
    std::printf("  %d 轮 x %d 字节，用时 %lld ms\n", kLoops, kChunk, static_cast<long long>(elapsedMs));
    if (seconds > 0.0) {
        std::printf("  吞吐 %.1f MB/s，单轮 %.3f ms\n", totalMB / seconds,
                    double(elapsedMs) / kLoops);
    }

    QElapsedTimer t2;
    t2.start();
    constexpr int kCsLoops = 20000;
    quint32 sink = 0;
    for (int i = 0; i < kCsLoops; ++i)
        sink += checksum::ansiCrc16(data);
    const qint64 csMs = t2.elapsed();
    std::printf("=== 校验和压测 ===\n");
    std::printf("  %d 轮 x %d 字节，用时 %lld ms（校验和防优化值 %u）\n", kCsLoops, kChunk,
                static_cast<long long>(csMs), sink);
    if (verbose)
        std::printf("  CRC16/MODBUS 吞吐 %.1f MB/s\n",
                    (double(qint64(kChunk) * kCsLoops) / (1024.0 * 1024.0)) /
                        (double(csMs) / 1000.0));

    return 0;
}

} // namespace scc
