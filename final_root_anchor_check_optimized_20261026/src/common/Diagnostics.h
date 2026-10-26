#pragma once

// 分析构建开启统计、详细轨迹和额外自检；正式构建默认关闭并编译掉这些计算。
// 本开关不控制候选、评分、剪枝、缓存有效性或真实 truss 状态更新。
#include <chrono>
#include <ctime>
#ifndef ATR_DIAGNOSTICS
#define ATR_DIAGNOSTICS 0
#endif
namespace atr {
inline constexpr bool diagnostics_enabled = ATR_DIAGNOSTICS != 0;
inline auto diagnostic_now() {
    return diagnostics_enabled ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
}
inline std::clock_t diagnostic_clock() {
    return diagnostics_enabled ? std::clock() : 0;
}
}
