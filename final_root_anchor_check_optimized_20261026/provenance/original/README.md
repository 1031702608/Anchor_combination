# 可选辅助 anchor 降本替换：当前优化实现

<!-- algorithm-version-notes-20261025:begin -->
## 版本差异速览（2026-10-25 核对）

- 直接基线：final_root_fixed_partition_ehminus_20261024 当前的 optional anchor replacement 实现。先求原 I/F，再仅追加严格减少新增 anchor 数 q 的辅助变体；原候选保留，无收益或同开销不采用辅助边。
- 初始化和交换对齐：低层边不改变 partition、不进入 root/删除路径、不作为 follower；初始化仅一条 first-root 路径，交换仍枚举原多个 root。q 包含剩余核心 anchor 和选定辅助 anchor；旧 anchor 依赖 D 另做 q+|D|≤b 的预算检查，不额外要求该和也严格下降。
- 主要实现差别：以 Index/Cursor 复用工作区，沿后缀变化只更新关联辅助三角形；贪心选择后只更新受影响关系和得分；缓存比较使用核心边标签与实际被已输出变体使用的辅助边标签，并仍核对完整模型结构。
- 其他部分：保持前版确定性贪心顺序、严格降本判断、原候选保留、预算界、候选选择和交换接受规则；这是实现优化，不是新的选择策略。
- 2026-10-25 后续修复已在本目录直接完成：只扫描当前有效关系、增量更新得分、精确复用相同后缀、只收集非空并去重的旧 anchor 依赖；评分和候选规则保持一致。Enron b=100 同核交换 CPU 时间由 186.04 秒降到 123.49 秒，初始/最终 gain 仍为 8323/8935。完整正确性、时间和修改前备份见 [本轮修复与测试](review/helper_scan_fix_20261025/README.md)。原诊断仍保留在 review/enron_profile_20261025/，历史结果未覆盖。

<!-- auxiliary-kernel-followup-20261025 -->
- 2026-10-25 辅助检查后续优化：复用临时容器、免复制有效关系列表、紧凑边位置查找、仅在 D 变化时展开辅助输入。Enron b=100 交换 CPU 时间由 123.49 秒降到 100.32 秒，初始/最终 gain 仍为 8323/8935；完整候选和交换轨迹保持一致。见 [本轮辅助检查优化与测试](review/helper_aux_kernel_20261025/README.md)。

<!-- auxiliary-scan-followup-20261025 -->
- 2026-10-25 辅助检查第三轮：辅助候选准备只记 follower 数量，初次评分直接读有效 base 支持，压缩 pair 索引，并跳过单调性保证不变的重复评分。Enron b=100 交换 CPU 时间 100.32 → 95.49 秒；初始/最终 gain 和完整决策不变。小图仅观察到约 1%—2% 变化，应注意单次波动。见 [第三轮实现优化与测试](review/helper_aux_scan_20261025/README.md)。

<!-- auxiliary-position-bitmap-followup-20261025 -->
- 2026-10-25 辅助输入优化：辅助扫描直接维护核心位置，最多 4096 个位置使用有序位图，其余回退有序集合；辅助内核直接接收位置，取消边 ID 往返转换。Enron b=100 交换 CPU 时间 95.49 → 91.31 秒，候选、完整决策和 gain 保持一致。见 [位置与位图优化测试](review/helper_position_bitmap_20261025/README.md)。

<!-- auxiliary-redundancy-followup-20261026 -->
- 2026-10-26 辅助边冗余优化：零分关系跳过 helper 状态访问；核心缺口不变时只更新变化的 extra 关系；辅助标签增量直接合并，D 不变时复用原位集。Enron b=100 交换 CPU 91.31 → 90.88 秒，gain、候选和完整决策保持一致。见 [本轮检查与测试](review/helper_redundancy_20261025/README.md)。

<!-- measured-bound-storage-20261026 -->
- 2026-10-26 按主要耗时定位：共享上界计算为最大已测单项，改用经位宽证明安全的固定256/512位整数，超界回退动态整数。Enron b=100 交换 CPU 90.88 → 76.03 秒；上界、候选、决策和 gain 一致。详见 [瓶颈定位与存储优化](review/bottleneck_profile_20261026/README.md)。

<!-- auxiliary-pair-layout-followup-20261026 -->
- 2026-10-26 辅助边存储布局优化：按实测热点，将内部 (helper, core) 关系编号改为按核心位置连续存放；只改三处表达式及注释，评分/候选/决策/gain 和全部 helper 工作计数保持一致。Enron b=100 正式交换 CPU 76.03 → 76.70 秒（单次观察）；初始化本轮重新测量。详见 [辅助边热点与关系布局优化](review/helper_hotspot_20261026/README.md)。

<!-- auxiliary-static-initial-bound-20261026 -->
- 2026-10-26 辅助初始评分优化：按固定模型预计算每核心的单辅助最大初始支持，严格不足时整组判零；缺口1直接计分，其余保持原比较，保留内部关系布局。没有动态资格缓存，后续辅助评分、候选、轨迹和gain不变。Enron b=100 交换 CPU 76.03 → 75.25 秒（对本轮D6起点，单次观察）。详见 [静态初始上限优化与验证](review/helper_initial_bound_20261026/README.md)。

依据：[optimization_protocol.json](review/optimization_protocol.json)、[AnchorReplacement.h](src/common/AnchorReplacement.h)、[README.md](review/enron_profile_20261025/README.md)。

[查看这条算法演变的全部版本](README.md#version-index)。本节只说明版本差异；原有进度文字应结合原记录时间理解。

<a id="version-index"></a>

## 版本总索引

以下覆盖本轮讨论中的 root 初始化、R123/root 交换对照、EHminus 和辅助 anchor 检查主线。预算、输入包装或诊断开关变化不等于新算法。

| 目录 / 版本 | 类型 | 主要区别 |
|---|---|---|
| [final_root_ablation_20261017](../anchor_combination/algorithms/trace_causal_separator_exchange/diagnostics/final_root_ablation_20261017/README.md) | 早期算法对照 | 初始化枚举全部 root；原 Final 与 root Final 对照。 |
| [root](../anchor_combination/algorithms/trace_causal_separator_exchange/diagnostics/final_root_ablation_20261017/root/README.md) | 全 root 初始化 | 所有前沿 root 都生成路径；低层边参与删除。 |
| [final_root_equivalent_college_20261017](../final_root_equivalent_college_20261017/README.md) | 实现优化 | 保留全部 root；优化预算前缀与稀疏后缀扫描。 |
| [final_root_single_path_b100_20261018](../final_root_single_path_b100_20261018/README.md) | 单路径主线起点 | 初始化只保留第一组 root；交换保持原多 root。 |
| [final_root_single_path_b200_20261018](../final_root_single_path_b200_20261018/README.md) | 预算变化 | 与 b=100 使用同一算法，仅预算与输出位置不同。 |
| [final_root_single_path_20261018](../final_root_single_path_20261018/README.md) | 参数与入口统一 | 合并 b=100/200 入口；候选和交换语义沿用历史版。 |
| [final_root_single_path_cleanup_20261020](../final_root_single_path_cleanup_20261020/README.md) | 等价整理 | 整理 src 模块和数据流，不增加辅助边候选。 |
| [final_root_single_path_implopt_20261020](../final_root_single_path_implopt_20261020/README.md) | 等价实现优化 | 优化查找、重复遍历和三角形关联复用。 |
| [final_root_single_path_implopt2_20261021](../final_root_single_path_implopt2_20261021/README.md) | 等价实现优化 | 继续减少查找、只读复制和局部临时容器。 |
| [final_root_single_path_nodiag_20261021](../final_root_single_path_nodiag_20261021/README.md) | 诊断计算减少 | 删除仅用于日志的 sim.evaluate(X)，保留真实新解更新。 |
| [final_root_single_path_diag_switch_20261022](../final_root_single_path_diag_switch_20261022/README.md) | 诊断开关 | 正式关闭非决策统计；算法语义沿用 nodiag。 |
| [final_root_ehminus_exchange_20261024](../final_root_ehminus_exchange_20261024/README.md) | 候选族与分区变化 | 改连通判定，生成 core/扩展两类模型，低层边参与删除。 |
| [before_anchor_only_20261024_235405](../final_root_fixed_partition_ehminus_20261024/revisions/before_anchor_only_20261024_235405/README.md) | 历史修订快照 | partition 固定；局部路径变量仍为 EH 加低层边。 |
| [before_anchor_replacement_20261025_002525](../final_root_fixed_partition_ehminus_20261024/revisions/before_anchor_replacement_20261025_002525/README.md) | 历史修订快照 | EH 原路径不变；辅助支撑重分类，尚非可选严格降本。 |
| [final_root_fixed_partition_ehminus_20261024](../final_root_fixed_partition_ehminus_20261024/README.md) | 算法规则修正 | 先求原 I/F，只添加严格更省 anchor 的变体。 |
| [final_root_anchor_check_optimized_20261025](README.md) | 等价性能优化 | 增量维护局部辅助关系；可选降本规则保持一致。 |
| [enron_profile_20261025](review/enron_profile_20261025/README.md) | 诊断专用，非新算法 | 只增加计时与计数；不改变正式算法或实验结果。 |
| [exchange_r123_vs_root_first6_b100_20261017](../exchange_r123_vs_root_first6_b100_20261017/README.md) | 交换规则对照 | 相同初始化；只比较交换删除路径生成方式。 |
| [exchange_r123_vs_root_other11_b100_20261018](../exchange_r123_vs_root_other11_b100_20261018/README.md) | 实验范围变化 | 沿用前六图算法，仅扩充输入与运行管理。 |
| [exchange_r123_vs_root_selected14_b100_b200_20261018](../exchange_r123_vs_root_selected14_b100_b200_20261018/README.md) | 数据集与预算汇总 | 复用冻结对照程序；按图和预算组织结果。 |
| [final_root_single_path_livejournal_b100_20261018](../final_root_single_path_livejournal_b100_20261018/README.md) | 数据集包装 | 算法沿用统一版；绑定论文的 LiveJournal 图。 |

查阅辅助边机制时，重点依次看：`ehminus_exchange` → `before_anchor_only` 快照 → `before_anchor_replacement` 快照 → `fixed_partition_ehminus` 当前 src → `anchor_check_optimized`。两个快照名表示“修改之前”，不要按名字理解为修改后的算法。

“未加本轮辅助检查的原版”也不等于“从未使用 EHminus”：旧初始化已有 EHminus 删除变量分支，旧交换没有当前可选辅助 anchor 降本步骤。初始化单路径的限制从 b100 单路径版本开始，早期全 root 版例外；交换原 root 臂始终保留多 root。
<!-- algorithm-version-notes-20261025:end -->
