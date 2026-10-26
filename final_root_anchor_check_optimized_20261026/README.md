# Root 单路径初始化与可选辅助 anchor 替换（2026-10-26）

这是 302-CPU 当前算法的独立源码发布目录。初始化和交换使用同一套辅助 anchor 降本逻辑，预算通过参数传入；本版包含截至 2026-10-26 的实现优化。

## 版本来源

- 原研究目录：`/home/qhb/projects/final_root_anchor_check_optimized_20261025`。
- `src/` 中 25 个 C++ 文件及原模块说明逐字复制，未为发布修改算法。
- 辅助替换内核 `src/common/AnchorReplacement.h` 的 SHA-256：
  `76f97d837f3bd6a6d13f6d2842e464029826514070daa2d9fce8058788964f7a`。
- 逐文件校验值在 [provenance/source_manifest.json](provenance/source_manifest.json)。
- 根目录的 `Build.py` 和 `Run.py` 是此次新增的可移植入口。302-CPU 原始脚本保存在 `provenance/original/`，仅供追溯；原脚本依赖原服务器历史环境，不作为本目录的运行入口。

## 算法在做什么

1. **初始化**：按已有规则构造 partition，使用既定的 first-root 单条删除路径，扫描后缀，形成 anchor/follower 候选，通过原动态密度规则得到预算内初始解。
2. **可选辅助 anchor 替换**：先取得原后缀的核心 anchor 与 follower，再检查低层辅助边能否严格减少新增 anchor 数。只有更省预算才添加辅助变体，原候选保留；同开销或无收益不用辅助变体。
3. **交换候选**：保持原 partition 和多 root 删除路径。低层辅助边不连接 partition、不进入删除路径、不作为 follower；初始阶段和交换阶段共用辅助替换内核。
4. **选择与交换**：保留原候选分组、保留旧 anchor 的约束、上界排序、DP、真实 gain 检查及交换接受规则。已有 anchor 不计作新 follower；必要旧 anchor 依赖仍受预算约束。

当前实现复用有效辅助关系和临时工作区、增量更新受影响得分、精确复用相同后缀，并优化位置查找和保留上界的整数存储。最新一轮预计算固定模型中每个核心边可获得的单辅助最大初始支持：确定初始得分为零时跳过整组重复检查，缺口为 1 时按原顺序直接计分，其余仍精确比较。后续可能由零分转正的关系继续正常更新，选择顺序和算法规则不变。

## 环境与编译

建议 Linux、Python 3.9+、支持 C++17 的 GCC、OpenMP，以及 Boost.Multiprecision 头文件。研究环境使用 GCC 13.3 和 Boost 1.74。无需 GPU。

若 Boost 已安装到系统头文件路径：

```bash
python3 Build.py
```

也可以显式指定 Boost 头文件目录，目录下面应有 `boost/multiprecision/cpp_int.hpp`：

```bash
python3 Build.py --boost-include /path/to/boost/include --cpu 17
```

302-CPU 原环境可使用：

```bash
python3 Build.py --cpu 17 \
  --boost-include /home/qhb/projects/final_root_anchor_check_optimized_20261025/snapshot/tmp/RetentionBudgetDeps_20261011_ddUQ2Jp8/usr/include
```

构建按顺序生成 `build/root_single_final` 和 `build/frozen_root`，不并行占满 CPU。默认关闭非决策诊断；`--diagnostics` 用于需要额外日志时的诊断构建，不等于独立结果审计。

## 输入与运行

输入为**无表头、无注释、无空行的两列非负整数边列表**，每行形如 `u v`。使用已经准备好的数据文件；包装器预检输入并拒绝注释、负数或格式错误，不自动修改边顺序或图内容。原始 SNAP 下载文件若带注释，须先自行准备为上述格式。

```bash
python3 Run.py --graph /path/to/graph.edges \
  --budget 100 --output runs/graph_b100 --cpu 17

python3 Run.py --graph /path/to/graph.edges \
  --budget 200 --output runs/graph_b200 --cpu 17
```

`--budget` 是正整数参数；100、200 使用同一份代码。一次命令运行一个图，先初始化再交换。单次运行设为一个计算线程；`--cpu` 可选，用于 Linux 核绑定。选择本机可用的 CPU 编号。

运行目录保留命令、退出状态、初始化报告及交换轨迹。入口不自动运行原研究环境的离线双评估审计，因此不能把普通运行成功称作“独立审计通过”。正式算法本身的真实 gain 检查仍在源码中。

## 已有验证和实验范围

原研究环境已完成六类正确性测试，包括随机等价、位置输入、后缀复用、评分定向、有限图和本轮静态支持上限定向测试。最新实现的 College / Eu-core / Enron（b=100）完整非时间决策轨迹、每轮候选和 gain 均与优化前一致；27 个初始或接受交换状态通过独立逐边核验。另完成 College b=200 的正式端点和轮数检查。

| 最新实现 | b | 初始 gain | 最终 gain | 初始化 CPU 秒 | 交换 CPU 秒 |
|---|---:|---:|---:|---:|---:|
| College | 100 | 680 | 834 | 0.42 | 12.13 |
| Eu-core | 100 | 3506 | 4730 | 3.39 | 8.85 |
| Enron | 100 | 8323 | 8935 | 26.81 | 75.25 |
| College | 200 | 893 | 989 | 1.23 | 19.10 |

表中是诊断关闭的单次正式观察，不包含离线审计。此次发布已在 302-CPU 临时目录独立构建通过：两个二进制的 SHA-256 均与当前实验版本一致，26 个源文件与原项目逐字一致，新入口正确解析了三个图的已有报告；没有重新运行数据集。记录见 [provenance/publication_verification.json](provenance/publication_verification.json)。

[results/comparison_b100.json](results/comparison_b100.json) 保留与 GAS 的已有比较：
- College、Eu-core、Enron 是 2026-10-26 最新实现。
- 其他 11 个图是 2026-10-25 辅助边版本实测，尚未用最新实现复测，不应标成最新版的运行时间。
- 完整比较统一使用 wall 时间；GAS 来自历史单核记录，并非同日配对测速。
- Patents 缺少可确认的 GAS 算法计时，留空；不使用审计耗时代替。
- Amazon0505 的 GAS 真实 gain 为独立重评分 4795，原程序打印 4828 多计了 33。算法进程已完成，随后原审计流程因该差异失败；表中时间仅计算法进程。

没有附带数据集、编译产物、整个 Boost 快照或历史实验大目录。源码模块分布见 [src/README.md](src/README.md)；其中早期模块说明应结合本文件的当前版本说明理解。
