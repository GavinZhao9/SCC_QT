#pragma once

namespace scc {

// 无界面自测：核心逻辑断言。返回失败项数（0 表示全部通过）。
int runSelfTest(bool verbose);

// 吞吐压测：十六进制格式化/解析与校验和。返回 0 表示通过。
int runBenchmark(bool verbose);

} // namespace scc
