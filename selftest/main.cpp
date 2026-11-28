// 无界面自测入口：用 Qt Core 的容器与字符串，但不创建窗口。
#include "core/SelfTest.h"

#include <QCoreApplication>

#include <cstdio>
#include <cstring>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("WzmWorld"));
    QCoreApplication::setApplicationName(QStringLiteral("NSCC_selftest"));

    bool verbose = false;
    bool bench = false;
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (std::strcmp(a, "--verbose") == 0 || std::strcmp(a, "-v") == 0)
            verbose = true;
        else if (std::strcmp(a, "--bench") == 0)
            bench = true;
    }

    if (bench)
        return scc::runBenchmark(verbose);

    const int failures = scc::runSelfTest(verbose);
    return (failures == 0) ? 0 : 1;
}
