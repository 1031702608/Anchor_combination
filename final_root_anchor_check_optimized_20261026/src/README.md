# 统一 root 算法：源码阅读导航

302-CPU 的当前源码统一放在 `src/`，共 **22 个 C++ 文件、7,270 行**（含中文注释与空行）。先读两个入口和各自总流程，再进入对应模块。`review/` 保存备份、差异与核验记录，不属于运行时源码。

## 初始化：图与预算 → 初始 anchor 集合

```text
initialization/main.cpp
└─ FinalAlgorithmPipeline.h::run_final_algorithm
   ├─ CandidateGenerator.h：core-only 后缀、EH-minus 后缀、全边 singleton 三类生成器
   │  ├─ ComponentModel.h：两类局部模型及三角形支持关系
   │  ├─ RootDeletionPath.h：首组 root → 一条完整路径 → 全部合法后缀
   │  │  └─ common/root/RootedCanonicalCertificate.h：分组、BFS、删除优先级
   │  └─ graph/GraphAlgorithms.h：singleton 的分量发现与 follower 搜索
   ├─ FinalCandidate.h：保存候选并合并相同 anchor 集合的 follower
   ├─ DynamicDensitySelector.h：动态密度选择，按原并列规则补足预算
   └─ graph/TrussGainEvaluator.h：两套独立精确实现核对初始 gain
```

`CandidateGenerator.h` 按三类候选分为三个中文标注的部分；core-only 和 EH-minus 的过滤条件与统计仍各自保留。每个非空可处理模型只取既定顺序中的第一组 root，生成一条完整删除路径，保留这条路径的全部合法后缀。EH-minus 的 lower 边参与删除顺序。

`FinalCandidate.h` 保留为公共值类型，生成器与密度选择器都使用它；因此密度选择器不需要依赖整个生成器。

## 交换：初始 anchor 集合 → 持续接受正收益方案 → 自然停止

```text
exchange/main.cpp
├─ driver/ExchangeRound.h::build_raw_retention_index
│  ├─ candidates/CurrentSupportModel.h：本轮模型、高层依赖、root 视图和后缀扫描
│  ├─ retention/RetentionCandidates.h::build_labels：旧提升单元的依赖标签
│  ├─ driver/CandidateCache.h：依赖核验，复用或重建候选
│  │  ├─ candidates/PrefixOrder.h：多 root、预算前缀与稀疏检查点
│  │  └─ candidates/CurrentSupportModel.h：沿删除顺序扫描后缀
│  └─ retention/RetentionQueue.h：候选分组、上界细化和队列初始化
└─ driver/ExchangeRound.h::integrated_round::run
   ├─ RetentionQueue.h → RetentionLabelCompletion.h：精确 DP，按 H/serial 出队
   ├─ RetentionCandidates.h::restore：恢复 I、D、K、J 与完整证书
   └─ certificates/ReleaseEquivalenceBlockPlanner.h：释放分组与净增益下界 LB
      ├─ certificates/CertificatePortfolioBound.h：公共证书和损失调整
      └─ backend/ReverseFollowerLoss.h：单边释放的精确级联损失
```

交换仍遍历模型的多个 root 组。q 为新增 anchor 数，D 为必须保留的旧 anchor 集合；H 是保留集队列评分，LB 是删除后端的净增益下界。后端可行且 LB>0 才接受，main 完整重算真实 gain，核对增量至少为 LB 后更新状态。失败候选继续尝试；自然停止表示当前候选族没有可接受方案。

`CurrentSupportModel.h` 前半部是模型数据和扫描器，后半部是当前层模型构建与 root 视图。标签 DP、证书公共类型和释放规划器继续分开，因为它们具有不同输入、状态和核验职责。缓存的依赖核验、DP 的预算与强制保留条件、后端 I/K/R 和真实 gain 核验必须保留。

## 图内核与共用规则

`Graph.h` 保存图、分量数据结构、基础分解和原始精确评分，两种图输入共用插边逻辑；初始化时按原公共邻居顺序建立三角形侧边 ID 表，供数组评分器与释放后端只读复用。`GraphAlgorithms.h` 负责分量发现及单 anchor follower 级联，相同入队动作已提取为局部函数。`TrussGainEvaluator.h` 仅共享 anchor 输入规范化，两套评分的 peeling 和 gain 累加仍独立。共用 root 比较顺序仍是负距离、支持度、边 ID、局部位置。

| 范围 | C++ 文件数 |
|---|---:|
| 初始化（含 main） | 7 |
| 交换（含 main） | 11 |
| 共用 root | 1 |
| 图内核 | 3 |
| 合计 | 22 |

## 运行与复查

编译：`python3 Build.py --variant optimized --cpu 2`。

预览：`python3 Run.py --budget 100 --dataset college --dry-run`，预算可改为 200。100/200 共用同一套实现。

本轮直接基线为 `/home/qhb/projects/final_root_single_path_implopt2_20261021`，其源码和已有日志均保持原样。当前运行源码只在本副本的 `src/`；`review/baseline_manifest.json` 记录直接基线的哈希，`review/changes.diff` 保存完整差异。

候选生成器负责一次性保证 anchors/followers 有序、唯一且互斥，后续选择器不反复整理同一候选。两类交换缓存共用 `CandidateCache.h::Remapping` 映射旧、新编号；仍分别沿用原来的稠密/稀疏构造路径。`ExchangeRound.h::State` 留在堆上，保证队列所引用标签的地址稳定。临时 support 改为线程局部 `vector` 管理容量，避免多图复用时越界。

本批重新运行前六组 b=100：College、Facebook、Brightkite、Gowalla、YouTube、Google。日志为 `review/nodiag_<dataset>_b100/`；直接基线已有日志保留原样。编译与日志兼容检查通过，College/Facebook/Brightkite 已通过；其余三组等待低负载续跑。

## 本轮唯一算法源码修改

`exchange/main.cpp` 保留初始 `sim.evaluate(A,true)` 以及接受后 `sim.evaluate(J,true)`，后者生成下一轮需要的精确逐边状态，并核对真实增量至少为 LB。删除 `sim.evaluate(X,true)`，同时删除仅依赖它的 removed、L、V 和诊断计时。交换日志继续保留 before、after、Delta、LB、I、R 和新锚边 A。

X=A\R 仍用于预算和集合关系检查。完整 anchored 分解调用数从 1+2k 变为 1+k，其中 k 是接受交换的次数；不包含读图时的一次基础分解和初始化程序自己的评分。

候选构建、root 删除顺序、完整保留集 DP、删除后端、并列规则和自然停止条件均未修改。离线解析器兼容旧日志；新版只独立核验初始状态及每次交换后的状态。
