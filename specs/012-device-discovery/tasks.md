# 012 · 设备发现任务与验收记录

对应[需求](spec.md)、[实施方案](plan.md)和 [002 T05a](../002-client-architecture/tasks.md)。以下 T、AC 为 012 局部编号。第 1 版方案初审要求修改。A 的第 2 版独立复审、前置核对和实施交接见文末。

## 版本与准入

本轮起点 `feature/client-architecture`，HEAD `00570d50a8fcac3d2e4b5eef072a47ad39030772`。以下读取版本为 `spec.md`、`plan.md` 的 SHA-256 前 12 位。独立工作树仅作对照，链接为整合位置，未交付部分不从中引用头文件构建。

| 提供方 | 起草时的依据 |
| --- | --- |
| [001](../001-client-conventions/spec.md)、[002](../002-client-architecture/plan.md)、[003](../003-native-input-validation/tasks.md) | 001 `B78B4C6FF770 / E6D60DB6BE80`，002 `368C9A6DE065 / E6959DC69CDA`，003 `C99BB19D86EB / 8001B479EE42`。另核对 002 普通按键方案、任务和旧客户端。003 AC-01 只作探针对照。 |
| [004](../004-build-skeleton/tasks.md)、[005](../005-process-logging/tasks.md) | `6870B2383E6F / F8E02EF42CF3`、`C7A48F76832D / DD0102DEF077`。目标增量及受限诊断的边界。 |
| [006](../006-local-ipc/plan.md) | `.build/work-006/specs/006-local-ipc/` 的 `20D99D60FB12 / FFC73ACFDDBF`。对照主工作区相同的绑定身份边界。012 不增加消息或依赖 IPC 实现。 |
| [007](../007-config-compatibility/tasks.md) | `.build/work-007/specs/007-config-compatibility/` 的 `0A809F9FAC7C / AAC2821E98DC` 和同树公开头。T08 独立隔离预验不替代主仓交付。本项直接依赖 T03a，主工作区同名旧稿不能放行。 |
| [010](../010-config-transactions/plan.md) | `48DF2D048A2A / 6EB5B3F1ACAD`。只核对 Select、Remove 的交接和超时职责。T03b、T04、T05b/c 的真实接线不作为 012 的实施前置。 |

按 [002 的独立审查顺序](../002-client-architecture/plan.md)，主代理只调度。A、B、C 分别记录五个不同岗位。原设计与独立方案审查分别由两位不同的 `gpt-6.3-astra xhigh` 承担。实施、全新独立代码审查、审查通过后由第三位独立验证，分别由三位不同的 `gpt-6.2-sol xhigh` 承担。均用默认速度，禁用 1.5 倍速。禁止自批，验证者未参与同项设计、实施或审查。每项只以当前版本的方案 `PASS` 放行实施、代码 `PASS` 放行独立验证。其他结论仅 `CHANGES_REQUIRED`、`BLOCKED`。

每个独立范围各自审查、验证、提交。三份文档的提交与实现提交分开，实施随附对应测试、必要目标登记和验收记录。其他独立功能、模块、修复及构建变更均先依次更新对应的 spec、plan、tasks，再重新审查。修复先补最小反例和预期，复验反例和原正常路径。改公共接口时先同步双方文档。版本变化从最早受影响步骤复审，不借用旧结论。

## 第一阶段任务

每项按编号、AC、直接前置、范围和交付、验证方法及完成条件列出。路径相对 `apps/windows/motedeck-cpp/`。M 为共用检查，A、B、C 为合成矩阵，H 为单列实机。共同 AC 在对应范围各自核实，不要求前一范围提前实现后续代码。

- [ ] T01 · AC-01 至 AC-11 · 前置为 012 三份文件和上表提供方契约齐备。独立 Astra 分 A、B、C 在本页列版本、问题和审查结论。第 2 版须复核文末 R1–R5 和相应正反例。对照旧版、分期、身份规则、资源寿命、任务及预期实际可执行性，逐项复核 H 与 M 的隔离。每项独立结论可先于 T02。
- [ ] T02 · AC-01 至 AC-11 · 前置为相应 T01 方案通过及 [002 T03a](../002-client-architecture/tasks.md) 在主工作区实际交付。仅在本页核对主仓 007 T08 通过记录、代码版本和全量回归，目标 `motedeck_config`、`entity_key.h`、`parseEntityKey`、`entityKeyFromContainer`、`Issue` 容量和无效值、B2 向量与选择冲突规则。记录 M 的基准。签名或语义有差异先同步复审，全部匹配后才允许改代码。

A 的 T01 已获独立复审 `PASS`，T02 已在主工作区核对。两项的 A 记录见文末。

### A · 设备候选

- [x] T03 · AC-01 至 AC-04、AC-06、AC-09、AC-10 · 依赖 A 的 T01 和 T02。仅在 `src/device/discovery/`、`tests/device/discovery/` 和两处 CMake 清单交付配对表、已选复核、请求槽、可注入时钟及工作线程、合成源和测试。按 M、A1–A7 对照新旧语义和失效路径。交付可单独构建的 A 待审版本和文件清单。
- [x] T04 · AC 同 T03 · 依赖 T03。全新 Sol 只在本页记录 A 的代码、测试、目标和依赖审查。按 M、A1–A7 复核完整实体键、未配对及冲突处理、当前轮次、取消后迟到和线程所有权。A 当前版本 `PASS` 方可验证。
- [x] T05 · AC 同 T03 · 依赖 T04 的 `PASS`。另一位 Sol 按 M、A1–A7 独立运行并逐 AC 记录版本、命令、样本数、结果和偏差。两配置通过、未查询硬件且无隐私差异，才验收 A。

### B · Windows 配对源

- [ ] T06 · AC-01 至 AC-06、AC-09 至 AC-11 · 依赖 B 的 T01、T02、T05。仅在 `src/platform/windows/device/paired/`、`tests/device/paired/`、`tests/device/manual/` 和两处 CMake 清单交付 WinRT 工厂、SDK 替身、配对复核、只读手工入口。按 M、B1–B5、H0–H1 静态核对调用和隔离，不在自动测试触发设备。交付独立 B 待审版本。
- [ ] T07 · AC 同 T06 · 依赖 T06。全新 Sol 在本页记录 B 代码和变更清单审查。按 M、B1–B5 和 H0–H1 跟踪实际工厂和替身共用的验证路径、配对限定、及时撤销、MTA 生命周期及探针授权，B 当前版本 `PASS` 方可验证。
- [ ] T08a · AC 同 T06 的离线部分 · 依赖 T07 的 `PASS`。另一位 Sol 按 M、B1–B5 做双配置离线验证和 H0 构建。记录本轮源、生成配置、B 的独立目录、B 宿主与加载依赖的文件清单及摘要，封存完整的可复现实机检查版本。离线通过且能独立重取 B 版本才可勾选，仅放行 C 的离线开发。
- [ ] T08b · AC-09、AC-11 · 依赖 T08a。由 T08a 验证者核对 B 的受审版本及摘要，在 B 隔离目录按 H0–H1 实测。两轮首台必需条件均满足、无副作用才验收 B。不得用 C 版宿主、C 的观测或未复审的文件代签。B 快照丢失时按受审源和同配置重建并重新核验 T08a。任何实际改动重走受影响的 T06–T08a。

### C · 当前实体的 HID 归属

- [ ] T09 · AC-06 至 AC-11 · 依赖 C 的 T01、T02、T05 及 T08a。仅在 `src/platform/windows/device/hid/`、`tests/device/hid/`、原手工宿主和两处 CMake 清单交付枚举、属性与状态核验、本地接口集合、合成测试和宿主复核模式。按 M、C1–C7、H0–H2 核对用同一请求重查配对及节点，无打开输入操作。交付 C 待审版本。B 实机记录未完成时保留该阻塞，不能代签。
- [ ] T10 · AC 同 T09 · 依赖 T09。全新 Sol 在本页记录 C 独立代码审查。按 M、C1–C7、H0–H2 复核路径不透明、所有权、错误传播、节点三元组与集合边界、宿主无业务副作用和构建隔离。C 当前版本 `PASS` 方可验证。
- [ ] T11 · AC 同 T09 · 依赖 T10 的 `PASS`。另一位 Sol 按 M、C1–C7 及 A、B 回归进行双配置离线验证，按 H0、H2 重查首台样机，逐 AC 记录实际证据。宿主本轮后查不能复用 B 的旧结果。两类必需项都通过才验收 C。
- [ ] T12 · AC-01 至 AC-11 · 依赖 T05、T08a、T08b、T11。汇总本页已独立核实的版本、逐条 AC 和 H 各机型记录，向 002 T05a 交付对照。缺少首台实测或任何必需项不勾选。T05b 的输入源与描述、T05c 的切换和重连、T11 联调、第二阶段补测保持各自状态。

## M · 每项共用的构建及隔离检查

M1. 保留原改动，先列 `git status --short --branch`、`git branch -vv` 和受审文件摘要。使用与已交付 007 相同的本机 Qt 前缀和固定归档。下例在根目录执行，范围参数依次为 A、B、C。选择全新、未被共享的目录。若本机没有提供 `MOTEDECK_GTEST_ARCHIVE`，沿用 004 的固定来源和摘要校验。

```powershell
$scope = 'A'
$build = ".build/verify-012-$scope"
if (Test-Path -LiteralPath $build) { throw 'Choose a fresh verification directory' }
if (-not $env:QT5_ROOT) { throw 'Provide the MSVC x64 Qt 5.13.2 prefix' }
$env:Path = (Join-Path $env:QT5_ROOT 'bin') + ';' + $env:Path
$options = @('-S', '.', '-B', $build, '-G', 'Visual Studio 17 2022', '-A', 'x64',
    "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT", '-DBUILD_TESTING=ON')
if ($env:MOTEDECK_GTEST_ARCHIVE) { $options += "-DMOTEDECK_GTEST_ARCHIVE=$env:MOTEDECK_GTEST_ARCHIVE" }
cmake @options
if ($LASTEXITCODE -ne 0) { throw 'Configure failed' }
$groups = @('discovery')
if ($scope -in 'B','C') { $groups += 'paired' }
if ($scope -eq 'C') { $groups += 'inventory' }
foreach ($mode in 'Debug','Release') {
    cmake --build $build --config $mode --parallel
    if ($LASTEXITCODE -ne 0) { throw "$mode build failed" }
    ctest --test-dir $build -C $mode -N
    if ($LASTEXITCODE -ne 0) { throw "$mode discovery failed" }
    foreach ($group in $groups) {
        ctest --test-dir $build -C $mode -R "^$group\." --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$mode $group failed" }
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode regression failed" }
}
```

M2. 登记每组实际测试名和参数组数，核对原组无缺失，单独新组与全量均无漏项、跳过、超时或失败。核查每个替身调用历史，实际 SDK 工厂创建和业务目录访问均为零。比较受审配置的实际目标图、链接命令、`dumpbin /dependents` 和 Release 交付文件名及字节数。对照该范围接入前同工具链基准，单列新增库、测试及手工目标大小、增量与原因。手工程序不在默认输出和发现列表。B、C 在另一干净目录追加 `-DBUILD_TESTING=OFF` 配置，确认无测试和手工目标，构建无 GoogleTest、无 SDK 外依赖。不得为本项关闭原组或更改共享选项。

M3. 各范围交付本组 `OutputPrivacy.SyntheticFailure`。先验正常样例和第 6 节可观察的失败字段。另启动自身同名单测子进程，严格限定为本组测试程序，使用独立的临时目录及只传给该子进程的环境标志防止递归。禁用失败即中断和交互崩溃框。不要收集其他进程或桌面的输出。

1. 子进程依次走真实验证分支。A 以同一非零端点跨容器制造 IdentityConflict，B 在读最后一个属性时抛有标记的模拟 SDK 错误，C 以节点跨容器制造 IdentityConflict。调用同一生产判定代码后，先断言确实到达相应失败和清理状态，再用正常检查用的安全布尔断言故意要求成功，附固定场景标记。原输入包含合成地址、端点、短标签、实体键、路径及错误正文。禁止直接比较会展开这些原值的对象。
2. 父进程用各自独立的管道并发排空 stdout 和 stderr，指定临时 `--gtest_output=xml:...`。只对自身创建的合成测试子进程使用 `DEBUG_ONLY_THIS_PROCESS`，创建线程用 [WaitForDebugEventEx](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-waitfordebugeventex) 逐个接收该子进程的调试事件，按事件提供的字符串范围及编码有界核对 OutputDebugStringA/W，逐事件继续并按 API 释放文件句柄。不得系统级监听或接入用户进程。每路上限 1 MiB，截断、无法读取、事件未处理或解析失败均判验证失败。
3. 每路放置独立的非敏感阳性标记。必须读到 stdout、stderr、调试 A 和 W、XML 各自标记，stdout 和 XML 还须有指定用例唯一预期断言、相同的失败场景编号。检查子进程退出 1 且仅该断言失败，异常退出或其他失败不能通过。先用独立内存副本插入每种敏感标记验证检测器能命中，实际捕获按 UTF-8、UTF-16、大小写和 XML 转义核对真实合成标记及短标签片段零命中。只报告通道、场景和数量，不回显捕获内容。
4. 子进程在受控作业内运行，10 秒单调期限内须收到退出、读到两路 EOF 并完成回收。失败或超时只终止本用例的自建子进程，继续排空其调试事件并回收线程、句柄及临时文件，清理预算 5 秒。任一步未确认均失败。专用根除预期报告外不应有日志、设备表或配置，清理后不残留。实际角色日志与 ZIP 的合成标记复验留 T05b/c 及 002 T11。

## 离线矩阵

下列为拟用 GoogleTest 名。用 [007 B2](../007-config-compatibility/tasks.md) 人工固定的 A、B 和字节序向量作独立期待，不以被测转换生成期望值。所有样例只用合成数据。逐次检查完整行集、顺序、身份、状态、错误步骤和原因、外部调用次序及次数。不能只比较数量。旧版行为对照[选择](../../apps/windows/motedeck/tests/test_remote_selection.py)和[硬件系列及多端点](../../apps/windows/motedeck/tests/test_chromecast_recovery.py)用例。

| A 组 | 操作与预期 |
| --- | --- |
| A1 · `PairedCatalog.NamesAndEligibility` | 两种名称分别构造原样、混合大小写、29 种首尾空白。连接真、假、未知，端点 ID 为空或非空，均只给对应目标行。空白、长 s、全角、中缝双空格、控制字符、嵌入零、近似后缀、未配对、容器缺失、非法 UUID、整数 0 和 1 均无候选。错误档案为 Request/InvalidProfile，不发起扫描。分别把 Chromecast 中的 s 换为 U+017F 或 st 换为 U+FB05、U+FB06，三项均不得进入候选。 |
| A2 · `PairedCatalog.DeduplicateAndLimit` | A 同一名重复、不同端点和两个别名，B 同名，倒序后仍只出 A、B，连接矛盾为 Unknown。混入独立不支持项不显示，同容器不同 ID 的合法名加空名或错误名为 Match/ProfileConflict。同一 ID 的双别名合并名称位，不同 ID 同名不同容器仍分离。两个缺 ID 不算同端点。两个有效容器同名同 ID，或同 ID 同容器却一支持一 Blank、BLE 标志矛盾，正逆序均 Match/IdentityConflict。127 个其他容器加一目标及重复行成功，再加第 129 个不同容器为 Capacity，零部分行。全部跳过与系统错误分别为 Ready 空表和 Failed。 |
| A3 · `Choice.CurrentRoundOnly` | 首轮核对 A、B 当前成员，旧键、不在表的合法键、短前缀、大写、旧模拟键及档案别名均拒绝。相同键不允许使用另一个所有者的 Round。成功后以 A2 的跨容器同 ID 批次正逆序刷新，各次 Failed，旧 Round 与旧行都不得 Eligible。另建 007 当前档案正确、expectedActive 匹配但目标键已登记其他型号的合成快照，available 不含该键，单独 Select 调用 `prepare` 返回 Settings/Merge/ProfileMismatch，无候选，原快照不变。 |
| A4 · `Choice.RefreshAndRetry` | 首轮 A、B。第二轮开始后 A 立即不可确认，失败保留展示行，旧 Round 永久失效。第三轮仅 A，B 不可用。空表清除候选。再次加入 B 只接受新 Round。旧轮取消、被关闭及迟到完成不改变新所有者或登记。 |
| A5 · `SelectedRecords.OnlyWithinBoundEntity` | 只匹配 A。A 两端点及重复 ID 去重，B 同名不能补位。A 中经典和 BLE 共存优先 BLE，BLE 错名加空名仅保留空名，全部错名拒绝，不回退经典。无 BLE 时保留可用记录。A 仅空名可复核已选但不能新选。同端点双别名合并、两个名称位均在，计一次。A1 三种折叠名在已选路径均为 Chromecast。端点全缺、目标消失、同 ID 跨容器、同 ID 矛盾大类分别为 Match 的 Unconfirmed、NotFound、IdentityConflict、IdentityConflict。 |
| A6 · `Queries.SettleOnceAndDrain` | 对照第 3 节逐格断言四个操作和清理快照。默认期限前一拍成功，等于及后一拍均 Request/Timeout，更短期限优先。先成功后迟 poll 仍 Success，改为先 cancel 则 Retired(Success) 且不发布。先失败后 cancel 为 Retired(原错) 和 Failed。Pending 时 cancel 为 Retired(Cancelled)，同拍到期为 Retired(Timeout)。每次用 close 替换 cancel 再核对 Closing 及清空。 |
| A6 · `Queries.LateCleanup` | 阻塞替身。未消费的 Done 拒绝新工作。先结算超时，在 poll 前释放并注入清理失败，poll 只给 Timeout 一次，同时有 cleanupFailed。另在消费后再失败，先见 Draining、AlreadyConsumed 和 Busy，释放后为 Sealed，重启返回 CleanupFailed，waitClosed 两次均 ClosedUnconfirmed。成功清理对照重新可用，Idle 再取消为 NoRequest。 |
| A7 · `Queries.StartFailureAndOwnership` | 到期、启动失败、启动时分配失败直接 Request/Timeout、StartFailed、Capacity，无 poll 结果。007 目标解析分配失败为 Request/Capacity，容器转换、发布前行表分配失败为 Match/Capacity，前次行仅展示。源抛带标记的普通异常为 ReadPaired/Unexpected。实际 Worker 加闩锁确认工作在另一线程，close 前 waitClosed 为 NotClosing，关闭中和关闭后 start 均 Closed。重复 close 为 AlreadyClosing 或 AlreadyClosed，清理成功后 waitClosed 两次均 ClosedConfirmed。 |

| B 组 | 操作与预期 |
| --- | --- |
| B1 · `BleEnumeration.RequestAndGuid` | SDK 替身断言配对选择器参数为真，实际请求恰含两项 AEP 属性。构造 Data1 至 Data4 不对称 GUID 对照 007 字节序向量，另测带括号大写、32 位文本事实一致。错型、保留及缺容器跳过，38 位合法值通过，39 位及超长声明只查长度，不复制该文本。伪未配对不入表。不得发起其他设备操作。 |
| B2 · `BleEnumeration.RecordProjection` | 重复和大小写不同的 ID 分组，BLE 前缀大小写不敏感，空或嵌零 ID 不参与已选复核。布尔、缺项、异型和相反状态分别检查。A、B 混排先在 A 的 Catalog 列出，再以新脚本只复核已选实体。第二次读取次数增加，故意移除目标后不返回旧结果。同一非空 ID 在 A、B 容器各出现一次，正逆序均 Match/IdentityConflict，旧资格失效。不同 ID 及两个缺 ID 的同名容器依然分离，双别名同 ID 合并。 |
| B3 · `BleEnumeration.ErrorsAndLifetime` | MTA、选择器、创建操作、配对及最后一项属性读取分别注入拒绝。按 Apartment、EnumeratePaired、ReadPaired 核对 Access 和 HRESULT 原码。配对对象缺失为 ReadPaired/Malformed。操作自行 Canceled 为 EnumeratePaired/Interrupted。ErrorCode、GetResults 分别抛 E_FAIL 为 EnumeratePaired/System。终态已知逐项检查释放属性和集合、Close 一次、释放操作、反初始化一次。未取得操作不 Close，初始化失败不反初始化。清理成功后可重试。 |
| B3 · `BleEnumeration.UnconfirmedClose` | Status 抛 E_FAIL，EnumeratePaired/System，尝试取消一次、不 Close、不取结果，清理未确认。另测已知终态 Close 抛错，无前错为 Cleanup/CleanupFailed，有前错保持原错。均保留首清理 HRESULT、释放本地引用和 MTA，禁止复用，waitClosed 为 ClosedUnconfirmed。 |
| B4 · `BleEnumeration.TimeoutAndBounds` | Started 挂起后主动撤销或到期，分别为 Request/Cancelled、Timeout。Cancel 只一次，每 25 ms 复查，假钟推进验证不空转。迟到 Completed、Error、Canceled 均不取结果，Close 一次后可复用。Cancel 抛错后仍等待至终态才 Close，或下一次 Status 抛错则不 Close。两者均不重试取消，保留首错和清理错，最终封锁。持续 Started 时仅 Pending 清理，不报告关闭，最后由夹具放行。 |
| B4 · `BleEnumeration.StorageLimits` | 4096 行含重复、单字段 32768 码元、不同 ID 合计 4194304 码元分别在上限成功，增加一单位为 ReadPaired/Capacity，无半表。以重复容器避免触发候选数限制。 |
| B5 · `ProbeControl.Paired` | 执行下文 P 的全部适用分支，B 不支持 interfaces 模式。 |

| C 组 | 操作与预期 |
| --- | --- |
| C1 · `InterfaceJoin.SelectedContainer` | 先列同名 B 的相同 PID，再列目标 A。仅返回 A，交换顺序、接口名改为无含义标记、路径内伪装目标型号均不影响归属。无效档案或键时 BLE、HID 调用为零。B 有接口而 A 无接口报 NoInterface，A 配对消失则 HID 调用为零。 |
| C2 · `InterfaceJoin.FamilyAndRevision` | 用下方两个完整形式及混合大小写、可选后缀、同型号简写加完整形式和纯类别作对照。分别核对 9450 的 0110、011B，9451 的 0105。其他 VID、9452 单独出现时排除。目标简写独存、类别独存、无前缀、五位字段、拼接、未知前后缀、错构与有效共存为 Hardware/Unconfirmed。简写与完整型号冲突、不同修订或跨节点入选三元组矛盾为 Hardware/IdentityConflict。 |
| C3 · `InterfaceJoin.DuplicatesAndCollections` | 同一路径大小写变体、同节点合并，另一路径同节点保留，硬件与状态只查一次。相同路径不同节点为 Interface/IdentityConflict。不同路径同节点不同容器和同路径同节点不同容器均为 Container/IdentityConflict。A、B、Root 两两替换及倒序均查，其他容器不查型号。CompareStringOrdinal 返回 0 加错误 87，断言 Interface/System、Win32 原码 87、整组拒绝且不继续比较。 |
| C4 · `HidInventory.PropertyFailures` | 信息集创建或枚举中断为 EnumerateHid/System，cbSize 错误为 Interface/System，均保留注入 Win32 原码。探长后变长一次可重试，始终增长为原步骤 System 加 122。路径截断、容器错型错长、硬件列表奇数字节或无双零分别为 Interface、Container、Hardware 的 Malformed。属性不存在为原步骤 Unconfirmed 加 ERROR_NOT_FOUND。NULL 为 Container/Unconfirmed，Root 单独排除。节点未启动或有问题为 Node/Unconfirmed，配置管理器一般失败为 Node/System 加 CONFIGRET。 |
| C4 · `HidInventory.Capacity` | 枚举成功 4096 项，第 4097 次分别正常结束、成功和操作失败，期望继续核对、EnumerateHid/Capacity、EnumerateHid/System。对详情及硬件列表构造总缓冲 1048576 字节和加一，对含重复的活动项路径构造累计 4194304 码元和加一。上限内合法成功，超限分别为 Interface 或 Hardware 的 Capacity。 |
| C5 · `HidInventory.CancellationAndCleanup` | 枚举前、中、发布前撤销及共享预算到期，首错为 Request/Cancelled 或 Timeout。仅销毁失败为 Cleanup/CleanupFailed，先有读取错误保留读取步骤及原码。分别在撤销后和超时未消费时令销毁失败，核对清理快照、首次清理 Win32 码、封锁和 ClosedUnconfirmed。成功创建和销毁尝试一一对应，未创建不销毁。正常关闭全部记账归零。 |
| C6 · `HidInventory.FreshObservation` | 先有有效选择，后取新配对快照和接口快照，分别改变连接状态、容器、节点或修订。核对每次读取和顺序、当前结果、同一查询只消费一次，汇总无 ID 和路径。只有同一次请求的有效事实参与关联。不得调用打开、注册、解码或动作接口。 |
| C7 · `ProbeControl.Interfaces` | 执行 P 的全部适用分支，并在 C 版本重跑 paired 控制回归。不能替代 B 的 H1。 |

C2 对照的合成硬件 ID 为 `HID\VID_18D1&PID_9450&REV_0110&MI_00&Col01` 与 `BTHLEDEVICE\{00001812-0000-1000-8000-00805f9b34fb}_DEV_VID&0118D1_PID&9451_REV&0105_C00000000`。只用于属性解析，禁止从路径中寻找这些片段。C3 另按先后两轮把 A 的同名路径改给 B，第二轮应为 EnumerateHid/NoInterface，无前次遗留。

### P · 宿主控制的离线反例

B5、C7 将合成控制台、权限、目标确认、输出和源注入与宿主共用的 `runProbe`，不打开系统设备。每项独立断言配对和 HID 枚举次数、返回码、先后、调用目标与唯一消费、关闭和输出白名单。确认输入中嵌入伪身份时不得回显。真实工厂调用均为零。

| 输入与控制步骤 | 配对 / HID 次数 | 退出码及其他要求 |
| --- | --- | --- |
| 参数错误，B 使用 C 模式，非普通权限、权限未知、非交互、任一标准流重定向 | 0 / 0 | 2，不创建源 |
| 首次不同意、EOF、分类无效 | 0 / 0 | 3，不创建源 |
| 首次同意后无匹配、同名多台、第二次拒绝或 EOF | 1 / 0 | 3，未复核 |
| 第二次交互条件丢失、Round 失效、首轮查询失败 | 1 / 0 | 分别 2、4、4 |
| 已确认，目标消失、容器替换、改名为另一别名、另一台新增同名、仅 Blank、重查失败 | 2 / 0 | 4，不能以新实体替换 |
| 两轮目标一致，连接为真、假或未知 | 2 / paired 为 0，interfaces 为 1 | 0，三态不互换，H 的实机通过另判 |
| HID 失败、销毁未确认 | 2 / 1 | 分别 4、5。B 另以配对清理失败核对 5 优先于 4 |

## H · 真实硬件单独验收

**H0 · 前提和入口。** 以下构建不需要硬件。构建及封存不启动程序。仅 H1、H2 由当前范围独立验证者在允许只读验收的 Windows 交互桌面、普通权限和明确的测试设备上执行。确认旧程序、其他输入测试和接收均未参与本轮，不能擅自关闭用户程序。使用 M 的已审目录，双配置显式构建手工目标，真实测量使用 Release。若没有可用样机、无法确定所选实体或无确认条件，停止实测，注明原因，不影响离线记录。不能通过新增配对、修改系统、读取用户配置、抓包、保存原始输出或使用提权绕过。

```powershell
foreach ($mode in 'Debug','Release') {
    cmake --build $build --config $mode --target motedeck_device_probe
    if ($LASTEXITCODE -ne 0) { throw "$mode probe build failed" }
}
$probe = Join-Path $build 'tests/Release/motedeck_device_probe.exe'
```

**H1 · B。** 先查 T08a 的 B5 负面对照，明确首次同意前零查询，第二次拒绝已发生一次配对枚举。用封存的 B 版本手工执行 `& $probe --paired`，确认读取、点明固定名称分类、核对该类唯一候选并确认目标。分别记录首次表和重查均为已配对、该名称仍出现、连接为真、同一完整实体核对成功、无身份冲突及正常退出。关闭后重新运行一次，宿主不能携带前次选择。连接未知或断开时只认可当次观察，不把本轮计为首台已连接基线通过。B 不读取 PID 或修订，待 C 单独确认。

**H2 · C。** 在同一受审 C 版本运行 `& $probe --interfaces`，重新完成 H1 的显式确认。现场核实当前配对、连接、同一容器、有效活动 HID 接口至少一项、所有入选节点正常、VID/PID/REV 与当台名义记录相符。再独立执行一次，比较去重前后数量及结论，不持有上次接口。无按键读取或拦截、配对或配置变化。首台必须实得 `18D1:9450 / 0110`，其他结果单列，不推断输入可用性。多台同名无法唯一定位时记录安全退出。双实体真实选择和切换另随 T05c、T15 实测。

宿主退出码约定为 0 表示上述模式取得完整观察且清理成功，2 表示参数或权限、交互条件不符，3 表示取消或无法唯一确认，4 表示查询失败或超时，5 表示清理未确认。0 仍须逐项核对 H 的连接和型号条件。记录仅含日期、版本、系统版本、权限、模式、运行次数、[方案第 7 节](plan.md)的允许字段、退出码及结论，不保留其他设备详情、真实容器、实体键、接口或屏幕原图。

| 实机对象 | H1 配对和重查 | H2 容器、节点、型号与修订 | 范围 |
| --- | --- | --- | --- |
| Chromecast Remote · 9450 · 0110 | 待实测 | 待实测 | 首台必需，不以 003、旧结果或合成回放替代 |
| Google TV Remote 名称 | 待实测 | 待实测 | 按实际 PID 和修订单列 |
| 9451 | 待实测 | 待实测 | 每种名称与修订分别核查 |
| 9450 其他修订 | 待实测 | 待实测 | 每种修订另列，002 T18 补测 |
| 两台同名真机 | 待实测 | 待实测 | 本宿主只验歧义停止，切换及输入另验 |

## 逐项验收与独立记录

以下每行后续追加实际日期、代理、受审提交号、未提交相对文件清单及逐文件 SHA-256、环境、命令、测试名和数量、实际结果、失败原因与证据位置。不同轮次、运行模式和实机分开。仅记录测试名或已有实验不足以勾选。

| AC | 任务及验证 | 当前结果 |
| --- | --- | --- |
| AC-01 | T03–T08a · A1、B1、B2 | A 独立验收通过。B 待实施。 |
| AC-02 | T03–T08a · A2、B2 | A 独立验收通过。B 待实施。 |
| AC-03 | T03–T08a · A3、A4、B2、B5 | A 独立验收通过。B 待实施。 |
| AC-04 | T03–T08a · A5、B2 | A 独立验收通过。B 待实施。 |
| AC-05 | T06–T08a · B1–B4 | 待实施 |
| AC-06 | T03–T11 · A6、A7、B3、B4、C5、C6 | A 独立验收通过。B、C 待实施。 |
| AC-07 | T09–T11 · C1–C3、C6 | 待实施 |
| AC-08 | T09–T11 · C3–C6 | 待实施 |
| AC-09 | T03–T11 · M3、A7、B3、B5、C5、C6、C7、H0 | A 独立验收通过。B、C 待实施。 |
| AC-10 | T02–T11 · M1、M2、H0 | A 双配置构建、回归及发布对照独立验收通过。B、C 待实施。 |
| AC-11 | T06–T12 · P、H0–H2 | 待实测 |

| 范围 | 原设计 | 独立方案审查 | 实施 | 独立代码审查 | 独立验证 |
| --- | --- | --- | --- | --- | --- |
| A | 第 2 版 | 第 2 版 `PASS` | 主仓 `6922fe4` 上的 22 项返工文件 | 首审 `CHANGES_REQUIRED`，二审 `PASS` | T05 `PASS`，两配置各 117/117 |
| B | 第 2 版 | 首轮要求修改，待复审 | 待 A | 待实施 | 离线待验证，实机待实测 |
| C | 第 2 版 | 首轮要求修改，待复审 | 待 B 离线验证 | 待实施 | 离线待验证，实机待实测 |

2026-12-27 · 原设计 `/root/t05a_design`。第 1 版交审范围为 `specs/012-device-discovery/spec.md`、`specs/012-device-discovery/plan.md`、`specs/012-device-discovery/tasks.md`。逐文件摘要随本轮交付给调度方，由独立审查人在本页追加审前版本，避免自引用。未改代码、未执行测试、未读取实机或用户数据。实施前须完成 T01、T02。

### 第 1 版独立方案审查与第 2 版处置

2026-12-27 · 独立方案审查 `/root/review_012`，HEAD `00570d50a8fcac3d2e4b5eef072a47ad39030772`。A、B、C 均为 `CHANGES_REQUIRED`。此处按审查者发回的首轮记录登记。未提交的 012 原稿逐文件 SHA-256 如下。

| 相对路径 | 首轮审前内容 |
| --- | --- |
| `specs/012-device-discovery/spec.md` | `E8C69708A5A2FD1772E668FAAFBD0A54822919D783C8CE7DA7504E96FD3DB1D5` |
| `specs/012-device-discovery/plan.md` | `7B6936009CA8C67274C07FCB720101604B2F5E1B5DFD5F33D11F446835C330CF` |
| `specs/012-device-discovery/tasks.md` | `7890982ADEBFCC665F02CA1AED0BD0AD8309A687C7EF6ACE3A1D153EC2A2C06B` |

2026-12-27 · 原设计 `/root/t05a_design` 第 2 版，范围同上，待另一位 Astra 复审。下表仅为设计处置，均未实施或验证。

| 问题 | 处置和复审依据 |
| --- | --- |
| R1 · 端点跨容器、双别名和名称比较差异、登记冲突 | AC-01 至 AC-04，方案第 2 节。发布前按非零端点检查，区分两类旧比较和 007 预检。A1–A5、B2 正反例。 |
| R2 · 结算、撤回、发布和清理错误不明确 | AC-03、AC-06、AC-09，方案第 3、6 节。状态表、清理快照、无抛发布和错误域。A6–A7、B3–B4、C4–C5。 |
| R3 · WinRT 撤销及寿命、容器长度 | AC-05、AC-06，方案第 4 节。一次取消、独立等待、终态 Close 和封锁，容器先查长度。B1、B3、B4。 |
| R4 · 路径与节点的歧义、标识判据、枚举上限 | AC-07、AC-08，方案第 5、6 节。比较错误整轮拒绝，归属双向一致，整串识别，边界与加一。C1–C6。 |
| R5 · 宿主分步授权、输出可验性及交审版本隔离 | AC-09 至 AC-11，方案第 7 节及 T08a、T08b、T09。M3、B5、C7、P、H0–H2 分离离线和实机，保留 B 受审快照。 |

### A · T01 第 2 版复审及 T02 前置核对

- T01（A）· 2026-12-27，转录调度方提供的独立方案复审记录。`/root/review_012` 在 `00570d50a8fcac3d2e4b5eef072a47ad39030772` 核对第 2 版，A 的结论为 `PASS`，R1–R5 已关闭。复审基准的 `spec.md`、`plan.md`、`tasks.md` SHA-256 前 12 位依次为 `2A36FA54C6AC / E5AAD2E879B4 / 1D0C829DD67E`。实施副本照录原稿后核对摘要一致。此为原审查结论的转录。
- T02（A）· 2026-12-27，`/root/implement_012a`。在隔离副本 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14` 核对 [007 T08](../007-config-compatibility/tasks.md#t08--主工作区正式验收) 和 [002 T03a](../002-client-architecture/tasks.md)。主仓文档 `a986709`、代码 `710c92a` 已交付，Debug、Release 各配置 46/46、全量 93/93。两提交均在实施基准历史内，007 配置源树与 `710c92a` 一致。核对 `motedeck_config` 公开实体头、`EntityKeyResult`、`parseEntityKey` 和 `entityKeyFromContainer` 的签名与正常、非法输入路径。公开容量错误为 `Issue` 的 `Reason::Capacity`，非法键、容器分别为 `InvalidSelection`、`InvalidContainer`。B2 的三个固定向量与旧模拟键以 007 文档为准，旧模拟键在语法解析后由 012 单独拒绝。007 已公开 `SnapshotView.available` 和 `prepare`，活动键匹配的单独 Select 仍拒绝异档案登记并返回 Settings/Merge/ProfileMismatch。分配故障实测见下。
- M 自查工具链沿用 007 已交付配置。Qt 5.13.2 MSVC x64 安装前缀可用，GoogleTest v1.14.0 本地归档 SHA-256 匹配 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`，对比基准为 `3329a94`。自查与基准分别使用独立构建目录。

### A · T03 隔离实施自查与当时的提供方阻塞

2026-12-27 · `/root/implement_012a` · 实施基准 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14`。在 `src/device/discovery/` 交付配对候选、已选记录核对、轮次、请求槽、默认工作线程及可注入时钟，在 `tests/device/discovery/` 交付合成源和离线测试。两处 CMake 分别登记静态库及 GoogleTest 目标。源、测试、两处 CMake 及规格文件清单和 SHA-256 存放在隔离副本的 `.build/check-a/implementation-sha256.tsv`。

- A1–A6 的七项状态和匹配用例随 `discovery.` 组执行。A7 已自查期限与溢出、工作线程启动和分配失败、目标解析早期分配失败、发布前结果分配、无分配发布、源异常和实际线程关闭。A7 的 007 库内分配反例仍阻塞后续审查与独立验证。
- M3 的 `OutputPrivacy.SyntheticFailure` 两配置通过。仅运行自建的单一合成子进程，stdout、stderr、调试 ANSI、调试 UTF-16、XML 的阳性标记均捕获。标准输出与 XML 确认指定用例唯一预期失败，合成敏感标记命中为 0，子进程、输出和临时目录完成回收。XML 核对复用 Qt Core。所有设备输入均由合成源生成。
- M1–M2 用本页命令构建隔离副本 `.build/check-a`，Debug 和 Release 各发现 104 项，`discovery.` 各通过 9/9，全量各通过 104/104。用 `git archive 3329a94` 构建 `.build/baseline-a/build`，两配置基准各通过 95/95。CTest JSON 列表的差异为新增的九项且各发现一次。目标图、详细链接命令、`dumpbin /dependents`、发布对照、两配置发现与运行结果见 `.build/check-a/`。两个 Release 构建各有 Qt 启动库缺少 `qtmain.pdb` 的既有 `LNK4099`。四个入口 DLL 导入列表相同，入口与翻译文件共六份，文件数和总字节差均为 0。新增 Release 静态库和测试程序单独计量。

**A7 阻塞。** `.build/provider-007/` 的独立探针使用从 `3329a94` 导出的 `motedeck_config` 和 Qt Core，并用系统 DbgHelp 记录调用栈符号。以 007 B2 的合成 A 值调用原入口，运行结果和符号栈分别在 `result-Debug.txt`、`result-Release.txt`、`stack-Debug.txt`。注入索引从 0 起，仅计探针可拦截的分配。

| 007 入口 | Debug 最小反例 | 对照 |
| --- | --- | --- |
| `parseEntityKey` | 第 2 次分配进入 `std::terminate`，探针退出 14。调用栈经转换构造 `EntityKeyResult`、移动 `EntityKey` 和 MSVC 字符串迭代器代理分配。 | 第 0、1 次注入返回 Capacity，退出 10。无注入成功，退出 11。 |
| `entityKeyFromContainer` | 第 0 次分配进入 `std::terminate`，探针退出 14。调用栈经同一结果转换构造及字符串移动。 | 无注入成功，退出 11。 |

Release 的同一探针没有触发上述 Debug 字符串代理终止。结果直接绑定常量引用，已排除探针调用方附加的结果移动。012 自身以预置的所有权指针交接批次、候选和结果，容量失败对照通过。当时 T03 暂停，主工作区恢复及复跑记录见下。

### A · 主工作区 T02 复核与 007 F06 交接

2026-12-27 · `/root/implement_012a` · 主工作区基准 `6922fe4`。复核第 2 版的三份主仓原稿摘要依次为 `2A36FA54C6AC / E5AAD2E879B4 / 1D0C829DD67E`，与 T01 复审输入一致。隔离副本 `.build/work-012a` 的 25 份交付文件逐项通过原清单 `EE676117509147211F528179DEAC6AFD9758B7E534ACBDADE0347D6DB30ADF9F` 的摘要核对。上节保留原隔离记录与反例。原探针证据清单摘要为 `B4DE8B61E7CBEB54AC3D04428BC56AFA6FBD4F951E5B16B9829343F47E184B79`。

[007 F05](../007-config-compatibility/tasks.md#f05--独立验收) 通过，F06 以文档 `bc9a622` 和实现 `6922fe4` 分拆交接。按当时两配置各配置 50/50、全量 107/107 核对前置交付。公开 `entity_key.h`、`EntityKeyResult`、`parseEntityKey`、`entityKeyFromContainer`、`Issue` 类型及无效值、B2 固定向量、Select 冲突约定与 T01 已审接口一致。修复在已有容量捕获范围内原位复制键值，原故障点可返回 `Validate/Capacity`。生产和测试 CMake 从当前版本增量接入。M 的接入前基准为当前提交 `6922fe4`。

### A · T03 主工作区候选交接

2026-12-27 · 实施 `/root/implement_012a`，记录接续 `/root/handover_012a`。基准为 `feature/client-architecture` 的 `6922fe44728850a7d6552d81334047c03f918708`。两处 CMake 在该基准上分别增加 `motedeck_device_discovery` 静态库、`motedeck_device_discovery_tests` 测试目标，发现前缀为 `discovery.`。12 份源码、8 份测试中，19 份与 `.build/work-012a/.build/check-a/implementation-sha256.tsv` 一致。`query_tests.cpp` 扩充 A7，覆盖 007 两入口的实测分配点和候选准备分配、旧行展示及旧轮次失效。当前 `spec.md`、`plan.md` 与 T01 复审版本逐字节一致。

#### 待审文件与版本

下表为未提交的 22 份源码、测试和 CMake 文件，另附 012 的规格与交接记录。前 22 行依表序拼接为 `大写 SHA-256<TAB>相对路径<LF>`，以 UTF-8 无 BOM 计算清单摘要 `71AD5764F11D1D0A937916651474E1803E856C3BA23847878392876C3A8208EE`。当前 `tasks.md` 含本表，整文件摘要随交接另报。

| 仓库相对路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `056161173379C57B80226BF17204329BACC19FA1403F221288E7AC1A07D2EBF1` |
| `apps/windows/motedeck-cpp/src/device/discovery/catalog.cpp` | `5DEA05D299BC9BF4239303DA556BE8F82136A4BB176ADCAA2992BE5D7F2B123A` |
| `apps/windows/motedeck-cpp/src/device/discovery/catalog.h` | `FBC0ABA2637CF3249467AE9D282F4D6C55C60998D49F1FB4EE1DDED385B31BB4` |
| `apps/windows/motedeck-cpp/src/device/discovery/failure.h` | `9AA98211BBA528A6C991CAAF3A8F3069ED7B8E93F72A61767FC6B637801CEC75` |
| `apps/windows/motedeck-cpp/src/device/discovery/identity.cpp` | `FC5C9595C1F48FB596FB44D680A0E4E21F82C39ABE91340452C557C08004AE6B` |
| `apps/windows/motedeck-cpp/src/device/discovery/identity.h` | `525E48561E0E1F65E480905741DFF6C49EB532522B0CF4F7BFB6753F88C415DA` |
| `apps/windows/motedeck-cpp/src/device/discovery/paired.cpp` | `0CF0AD9AAF65BE9CC76516D71537FDE2472A96707C9EA1BBDDF64F9DE5BA7166` |
| `apps/windows/motedeck-cpp/src/device/discovery/paired.h` | `C7C0E2085DAD3B1960793533F57FE8A3977D7226B17511A429D9361965EC7493` |
| `apps/windows/motedeck-cpp/src/device/discovery/query_control.cpp` | `8E820D6B7DB669FB8CA9044698FB3E02E5BF22A006824EB7F5E9F64942BE0765` |
| `apps/windows/motedeck-cpp/src/device/discovery/query_control.h` | `C8D0695B6DA30A4D4C634E4F1C0849C2AC0FB825987E65FD2E6A738EA2BB48D1` |
| `apps/windows/motedeck-cpp/src/device/discovery/query_slot.h` | `A48EA94207D4D6D7EC33DBACD8A7FCBFC1F2A19E132B5B4BC97ECA6288003BFB` |
| `apps/windows/motedeck-cpp/src/device/discovery/worker.cpp` | `1D7FAA089BAE50C0E1A5B01D35E5DAB12ED3B363AAC99C711473BB27CB80A774` |
| `apps/windows/motedeck-cpp/src/device/discovery/worker.h` | `D9616EE10003B5C2E9CD9DAB1CFF5CA5C0CDD5774CD6A2D3EDA3A005C0B4EDB3` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `FF564ADEE175F38943C81CEAF9FEB6F9F1ABEABC81317D91B36ABDC9E59E6ACD` |
| `apps/windows/motedeck-cpp/tests/device/discovery/allocation.cpp` | `0440B978A6A0930AD10B2AB040239E2F4C98C16D0F451D5411C356635F80722A` |
| `apps/windows/motedeck-cpp/tests/device/discovery/allocation.h` | `CE20AC330AB40CE0B988BDAEE8595AA83F0E48359B632FBFBAB17C5DA3B7DD0A` |
| `apps/windows/motedeck-cpp/tests/device/discovery/catalog_tests.cpp` | `43C3943D1CE1FDC8E404F8012E7277E469C0F2F65F2658BB9D331BB1734637F3` |
| `apps/windows/motedeck-cpp/tests/device/discovery/fixtures.h` | `597DE99991B8DDEE84BACAB160379963E2F0324E3C712B584FEA6DA47CF3D7E2` |
| `apps/windows/motedeck-cpp/tests/device/discovery/privacy_process.cpp` | `D6B4B9547145FF1DEF6C9AC78F3C31511C7030761B0A86CC79187AE61768043D` |
| `apps/windows/motedeck-cpp/tests/device/discovery/privacy_process.h` | `62E54632F935B71461B395E88F812E59FDAC4D2C6CD62CDA7D36A9FFE7C76ED1` |
| `apps/windows/motedeck-cpp/tests/device/discovery/privacy_tests.cpp` | `9D7B47822DE0CC2E57E406E5BA31922947586211B7E725E72CD9D555D070687A` |
| `apps/windows/motedeck-cpp/tests/device/discovery/query_tests.cpp` | `5999FA7F4DF48675345109FBC1B09F68316AB32382B6720C027C1A2DC9EE066C` |
| `specs/012-device-discovery/spec.md` | `2A36FA54C6AC6A40AAEF55C9D28FE6FECBD4F54DA90D8C16A49A0CFF283133E0` |
| `specs/012-device-discovery/plan.md` | `E5AAD2E879B4E6F8BA2D1337B4AB45CB9C58BFCA5078300094BE9E72022844E4` |
| `specs/012-device-discovery/tasks.md` | 接续前为 `94BCAD5017B4CDB7702812D40588B5482B51A64113E026EE3BEE4CB893550009`。 |

#### 已落盘的实施自查

候选目录 `.build/t05a-a-6922fe4/`，接入前基准目录 `.build/t05a-baseline-6922fe4/`，从 `6922fe4` 源码归档在其 `build/` 下构建。两者使用 VS 2022 v143 x64、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、CMake 3.24.2、Qt 5.13.2 MSVC x64、`BUILD_TESTING=ON` 和前述固定 GoogleTest 归档。接续核对读取现有日志、生成清单和摘要。

| 现有记录对应步骤 | Debug | Release | 目录内证据 |
| --- | --- | --- | --- |
| M1 · `cmake --build` | 完成 | 完成，日志含既有 Qt `LNK4099` | `configure.txt`、`build-<配置>.txt` |
| M1 · `ctest -N`、`ctest --show-only=json-v1` | 候选 116 项，基准 107 项 | 候选 116 项，基准 107 项 | `discover-<配置>.txt`，两目录 `tests-<配置>.json`。差集恰为 A1–A7 的八项和 M3 的一项。 |
| A1–A7、M3 · `ctest -R '^discovery[.]'` | 9/9，含 `OutputPrivacy.SyntheticFailure` | 9/9，含 `OutputPrivacy.SyntheticFailure` | `discovery-<配置>.txt` |
| A7 · 单独运行 `Queries.StartFailureAndOwnership` 并输出 GoogleTest XML | 1/1，目标解析 4、容器转换 4、候选准备合计 27 个分配点 | 1/1，目标解析 2、容器转换 2、候选准备合计 16 个分配点 | `a7-<配置>.txt`、`a7-<配置>.xml`。容器转换计入候选准备合计。 |
| 候选配置回归 · `ctest -R '^config[.]'` | 50/50 | 缺完成凭据 | `config-Debug.txt`。`config-Release.txt` 为空。 |
| 候选全量 · `ctest --output-on-failure --no-tests=error` | 116/116 | 缺完成凭据 | `ctest-Debug.txt`。缺 `ctest-Release.txt`。 |
| 接入前全量 · 同上 | 107/107 | 107/107 | 基准目录 `ctest-<配置>.txt` |

`provider-007/replay-<配置>.json` 记录了原探针对 007 两入口的既有复跑。Debug 每入口索引 0–3 均返回 Capacity，Release 每入口索引 0–1 均返回 Capacity。无注入及超出本次分配计数的对照成功，退出码分别为 10 和 11，无终止。集成 A7 对照在同一候选上通过 Request/Capacity、Match/Capacity、失败后旧行仅供展示和旧轮次失效、清理确认及下一轮成功。至此原提供方阻塞已解除。

该候选的 M2 已有目标图 `targets.dot`、详细构建日志和测试发现差集。其 Release 配置回归、全量回归、发布文件和 DLL 导入对照及新增产物字节数缺完成凭据。`compare.ps1` 为当时的对照脚本，其 `release-manifest.json` 和 `comparison-<配置>.json` 结果未落盘。以上为首审候选的实施自查及交接记录。

### A · T04 首审与 T03 返工

2026-12-27 · `/root/code_review_012a` 对 `6922fe44728850a7d6552d81334047c03f918708` 上的 A 候选执行独立静态审查，结论 `CHANGES_REQUIRED`。受审 `tasks.md` 摘要前 12 位为 `53A4D932AB18`，受审实现为上表的 22 文件清单。以下按第 2 版已批准的状态表、第 6 节和 M3 补齐反例与实施，无方案变更。

| 首审问题 | 最小反例与预期 |
| --- | --- |
| AC-06 · A6 · 迟到负载仍在析构时可复用 | 闩住唯一负载的释放，并先消费超时或撤销，释放未完时已消费请求须为 Draining 且不能受理下一轮。放行释放后才能确认清理并重用。若负载因清理失败废弃，先保持 Pending，完成释放后才封锁并报告 Unconfirmed。 |
| AC-03、AC-06 · A6 · 已结算错误被撤销覆盖 | 源先结算 `ReadPaired/Cancelled`，再撤销，视图应与直接 poll 失败一致，保留 Failed、原步骤及原码。对照首次主动取消应为 Cancelled。 |
| AC-09 · M3 · 敏感标记漏测 | 让带区别的原始名称进入分类，让带标记的异常正文实际经过生产错误转换。受控子进程仍仅有跨容器场景的一个预期断言。六路检查覆盖这些标记、大小写及 XML 编码，零命中。 |
| AC-09 · M3 · 越限清理与文件系统异常 | 令同一受控子进程在 stdout 超过 1 MiB，父进程须保留失败状态，同时有界排空并确认双 EOF。目录或报告操作失败须给固定断言，无路径和异常原文。 |

#### 返工候选版本

`/root/handover_012a` 在同一主仓基准实施返工。`QuerySlot` 在锁外释放废弃负载，释放完成后才登记最终清理。`Catalog` 依内部首次撤销标记区分主动取消和已结算失败，公开接口沿用第 2 版。M3 的标记名称实际进入分类，合成异常实际经过配对读取的生产错误转换。调试事件仅允许预期子场景中的一次 C++ 首机会异常交回子进程，额外或第二机会异常仍失败。超限管道继续有界排空到 EOF，报告文件操作归一为布尔结果和固定断言。

完整清单仍按前一候选的 22 行次序与摘要算法计算。以下 7 行替换同路径的旧摘要，其余 15 行继续沿用前表。返工清单 SHA-256 为 `CDF0B3E2C3ECA13ABB88EAFF2B2CA72D91E50030AE7C4FC664048CD552BC9969`。规格与方案仍对应 T01 审查版本。

| 仓库相对路径 | 返工 SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/device/discovery/catalog.cpp` | `F76437029D8DBA34E01ED2E4905377C042E3629D9134E7CED5D425B6F1BC317C` |
| `apps/windows/motedeck-cpp/src/device/discovery/query_slot.h` | `65A28C32DE81901BCABF86C9DFB610EB4D0EF5E9104F8F57D787A4397AB44F11` |
| `apps/windows/motedeck-cpp/tests/device/discovery/fixtures.h` | `51C02111D191EB89E2F52EDF599F997DE6D6A157E08D630391D7EC034FD151B8` |
| `apps/windows/motedeck-cpp/tests/device/discovery/privacy_process.cpp` | `F9AB184CEA5301C3E4ACD6028FD7F6F4EE541BEF0DFD0921A8394EDDCC339BF2` |
| `apps/windows/motedeck-cpp/tests/device/discovery/privacy_process.h` | `110947B22D57BD2B81238CF59D11104E7C326754B257FE73A4BCD54930EFB6DB` |
| `apps/windows/motedeck-cpp/tests/device/discovery/privacy_tests.cpp` | `EB59FD4EB9DACAF8982A188B191233EAC3F232420D0D1EEB427E0EAF4FA54F1B` |
| `apps/windows/motedeck-cpp/tests/device/discovery/query_tests.cpp` | `958D3F9CB6109061ABE8F64D10071D31C81305787E7CD3AFD6AF1961650C3B09` |

#### 返工实施自查

隔离构建目录为 `.build/t05a-a-rework-6922fe4/`，同工具链的接入前基准仍为 `.build/t05a-baseline-6922fe4/`。先仅在旧实现上加入 A6 的反例，Debug 运行 `ctest -R '^discovery[.]Queries[.](SettleOnceAndDrain|DiscardedPayloadCleanup)$' --output-on-failure --no-tests=error`，两项均按预期复现失败，记录在 `before-query-Debug.txt`。已结算的同名错误误转 Cancelled，另三种受控释放情况在闩锁放行前误报最终清理状态。

| 步骤 | Debug | Release | 返工目录内证据 |
| --- | --- | --- | --- |
| M1 · `cmake --build <目录> --config <配置> --parallel 4 --verbose` | 完成 | 完成，仍有既有 Qt `LNK4099` | `configure.txt`、`build-<配置>.txt` |
| M1 · `ctest -N` 与 `ctest --show-only=json-v1` | 候选 117，基准 107 | 候选 117，基准 107 | `discover-<配置>.txt`、`tests-<配置>.json` 和 `comparison-<配置>.json` |
| A1–A7、M3 · `ctest -R '^discovery[.]' --output-on-failure --no-tests=error` | 10/10 | 10/10 | `discovery-<配置>.txt`。新增 `Queries.DiscardedPayloadCleanup` 并重跑原组。 |
| 配置回归 · `ctest -R '^config[.]' --output-on-failure --no-tests=error` | 50/50 | 50/50 | `config-<配置>.txt` |
| 全量 · `ctest --output-on-failure --no-tests=error` | 117/117 | 117/117 | `ctest-<配置>.txt`，两配置均无漏测、跳过、超时或失败。 |
| A7、M3 · 测试程序 `--gtest_filter=Queries.StartFailureAndOwnership:OutputPrivacy.SyntheticFailure` 并输出 GoogleTest XML | 2/2，A7 为 4 / 4 / 27 个实测分配点 | 2/2，A7 为 2 / 2 / 16 个实测分配点 | `a7-m3-<配置>.txt` 和 `.xml`。按目标解析、容器转换、候选准备合计列数，容器转换计入最后一项。 |

M3 两配置均记录一次预期 C++ 首机会事件、唯一预期的跨容器失败断言、六路敏感标记零命中。单独的超限子场景保持捕获失败，保留 1,048,576 字节，确认两路 EOF、进程退出和目录清理。报告读取的缺失目录、空目录对照均返回失败。所有结果来自合成源和自建子进程。

M2 与 107 项基准比较，两配置各新增且仅新增 10 项 `discovery.` 测试。`targets.dot` 和 `target-diff.json` 记录新增的两个目标及五条依赖边。`release-link-comparison.txt` 记录四个发布入口的实际链接命令在归一构建路径后一致。`release-manifest.json` 记录四个入口的 `dumpbin /dependents` 结果逐项一致，六份发布文件总计均为 993,426 字节。隔离产物 `motedeck_device_discovery.lib` 为 1,124,942 字节，`motedeck_device_discovery_tests.exe` 为 850,432 字节，其 DLL 导入清单见 `comparison-Release.json`。

返工候选已满足 T03 的双配置可构建和文件清单交付条件，可交 T04 复审。上述结果为实施自查，T04 复审结论和 T05 的双配置独立验证仍待执行，A 的各条 AC 尚未完成正式验收。

### A · T04 独立代码二审

2026-12-27 · `/root/code_review_012a`，独立 gpt-6.2-sol xhigh，只读复审 `PASS`。基准 `6922fe44728850a7d6552d81334047c03f918708`，受审 `tasks.md` SHA-256 `CB0D6C9F73AB7B6CE0BE88145755ACF3C15EE201F72C60CE8C56E000D2FB7A78`，22 项实现清单 SHA-256 `CDF0B3E2C3ECA13ABB88EAFF2B2CA72D91E50030AE7C4FC664048CD552BC9969`。对照第 2 版方案、返工文件和已有自查证据复核下列四项。本轮为静态审查，构建和测试由 T05 独立执行。

- 迟到负载在锁外释放时，清理仍为 Pending，已取结果的请求保持 Draining。完成释放才确认清理，之后才允许重用或封锁。
- 撤销保留首次结算及其原步骤、原因和错误码。来源已结算的同名 Cancelled 仍保留为失败。
- 合成原始名称实际进入分类，带标记的异常正文实际经过配对读取异常转换。M3 核对六路数据和唯一预期断言。
- 捕获超限保持失败，同时有界排空并确认双 EOF。报告文件异常收敛到固定断言。

### A · T05 独立验收

2026-12-27 · `/root/verify_012a`，新独立 gpt-6.2-sol xhigh。A 的 M1–M3、A1–A7 均为 `PASS`。HEAD 与 22 文件、`spec.md`、`plan.md` 和验收前 `tasks.md` 摘要与二审版本相符。纳入 007 已交付的 `bc9a622` 文档与 `6922fe4` 修复。Windows x64、VS 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、CMake/CTest 3.24.2、Qt 5.13.2 MSVC x64。使用本机固定 GoogleTest 1.14.0 归档，校验 SHA-256 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`。

候选在新目录 `.build/verify-012-A/` 配置，接入前基准由 `git archive 6922fe4` 提取至 `.build/verify-012-A-base/source/`，构建于同目录的 `build/`。两者按 M1 设置 Qt 前缀、`BUILD_TESTING=ON` 和 `MOTEDECK_GTEST_ARCHIVE`，启用 VS 2022 x64，并加 `--graphviz=<证据目录>/targets.dot`。依次执行 `cmake --build <构建目录> --config <配置> --parallel 3 --verbose`、`ctest --test-dir <构建目录> -C <配置> -N`、`ctest --show-only=json-v1`、`ctest -R '^discovery[.]' --output-on-failure --no-tests=error`（候选）、`ctest -R '^config[.]' --output-on-failure --no-tests=error` 和 `ctest --output-on-failure --no-tests=error`。A7 和 M3 另以 `motedeck_device_discovery_tests.exe --gtest_filter=Queries.StartFailureAndOwnership:OutputPrivacy.SyntheticFailure --gtest_output=xml:<证据文件>` 直接复跑。未查询硬件，实际 SDK 工厂调用与用户业务目录访问均为零。各配置使用独立 TEMP、TMP、APPDATA、LOCALAPPDATA，测试夹具清理后残留为零。

| 步骤 | Debug | Release |
| --- | --- | --- |
| 构建 | 候选与基准均成功，无警告 | 候选与基准均成功，均有 12 条既有 Qt `LNK4099` 警告，缺 `qtmain.pdb` |
| CTest 发现 | 候选 117，基准 107 | 候选 117，基准 107 |
| 发现分组与配置回归 | 候选 10/10，候选与基准配置各 50/50 | 候选 10/10，候选与基准配置各 50/50 |
| 全量回归 | 候选 117/117，基准 107/107 | 候选 117/117，基准 107/107 |
| A7、M3 单独复跑 | 2/2，4 / 4 / 27 个分配点 | 2/2，2 / 2 / 16 个分配点 |

两配置保留原 107 项的测试名和顺序。新增 10 项均为单独 GoogleTest 用例，无 CTest 参数化实例、缺失、跳过、超时或失败。按用例内合成组合数、独立固定身份向量、阶段与错误原码核对下列证据。

| AC | 用例和逐项结果 |
| --- | --- |
| AC-01 | A1 `PairedCatalog.NamesAndEligibility`。四种名称写法、29 种首尾空白、三种连接状态和两种 ID 状态共 696 个有效组合。17 个拒绝样例含三种折叠字符与未配对。独立的 007 字节序向量匹配，错误档案在工作提交与读源前拒绝。 |
| AC-02 | A2 `PairedCatalog.DeduplicateAndLimit`。正逆序的多端点、双别名、同名两实体及未知状态输出核对完整行。两类同容器异名冲突与 5 种端点冲突的正逆序通过。有效容器上限 128，第 129 个触发容量失败，旧展示完整。系统错误与空表分别可辨。 |
| AC-03 | A3 `Choice.CurrentRoundOnly`、A4 `Choice.RefreshAndRetry`。两个当前键可选，其他所有者、缺席键、非法键及旧轮次均拒绝。正逆序冲突刷新、失败缓存、空表、重入、撤销迟到和关闭返回均核对。合成 007 快照的异档案 Select 返回 Settings/Merge/ProfileMismatch，活动键与可用集保持原值。 |
| AC-04 | A5 `SelectedRecords.OnlyWithinBoundEntity`。15 个已选匹配样例覆盖去重、双别名、BLE 优先、空名、三种折叠名、目标消失、缺端点及 ID 冲突。空名的新选对照为空，另一同名实体不能补位。 |
| AC-06 | A6 `Queries.SettleOnceAndDrain`、`Queries.LateCleanup`、`Queries.DiscardedPayloadCleanup`。核对默认期限的三个临界点、较短期限、5 种情形各走撤销和关闭、两种消费时序及成功清理对照。迟到析构 3 种情形在闩锁放行前保持 Draining/Pending，放行后才确认或封锁。核对替身读源、受理、重试及重复关闭观察。A7 `Queries.StartFailureAndOwnership` 通过启动失败、期限、容量、异常转换、跨线程与关闭回收。 |
| AC-09 | A7 的目标解析、容器转换、候选准备合计分别实测 4 / 4 / 27 与 2 / 2 / 16 个分配点，容器转换计入候选准备合计。容量失败分别返回 Request 或 Match 的 Capacity，旧展示保持且旧轮次失效。M3 `OutputPrivacy.SyntheticFailure` 双配置各观察到唯一预期的退出 1、固定失败断言、一次 C++ 首机会事件。stdout、stderr、调试 ANSI/Unicode、XML 原文及解码六路检测均命中阳性对照，敏感标记零命中。超限子场景各保留 1,048,576 字节并返回捕获失败，双 EOF、退出和临时目录清理已确认。空目录与缺失报告对照通过。 |
| AC-10 | M1、M2 的双配置构建、发现与全量回归、链接、发布文件、符号、库和测试产物均核对。结果见下。 |

M2 的原 50 个目标、194 条依赖边均保留。新增两个目标为 `motedeck_device_discovery`、`motedeck_device_discovery_tests`，五条新增边分别连接发现库到 `motedeck_config`、`motedeck_core`，测试到发现库、`gtest_main`、`Qt5::Core`。无新增手工宿主或实机测试项。四个 Release 入口的实际链接命令经构建路径归一后一致，`dumpbin /dependents` 每个入口的 DLL 列表一致。发布目录的 `MoteDeckReceiver.exe`、`MoteDeckService.exe`、`MoteDeckWatchdog.exe`、`MoteDeckWidget.exe` 分别为 217,088、218,112、217,088、222,720 字节，两份翻译为 1,078 和 117,340 字节，合计均为 993,426 字节。

Release 生成四份非空符号。三个 PDB 的候选与基准大小一致。`MoteDeckWatchdog.pdb` 从 4,067,328 字节变为 4,059,136 字节。符号流对照中两条含绝对路径的流各少一个 4,096 字节分块，归一路径后两流的长度分别仅差 2 字节和 0 字节。独立 Release 库 `motedeck_device_discovery.lib` 及测试 `motedeck_device_discovery_tests.exe` 分别为 1,124,838 和 850,432 字节。Debug 分别为 4,133,502 和 3,448,832 字节。测试 DLL 导入清单及前后发布文件、符号的明细见 `release-manifest.json`。

旧版对照补跑 10 个合成用例，覆盖选择、身份及多端点，全部通过。由于默认 Python 缺 PySide6 和 WinRT 投影包，用 `python -B -X utf8 -` 在内存单独加载 `SelectionContractTests` 的旧源码和 `DeviceRecordSelectionTests`，给旧代码的字符串路径提供导入替身并断言未调用 `unbox_guid`。采用原用例的配对源替身，真实 WinRT 调用为零，旧版临时目录无残留。

证据保存在两个独立构建目录的 `configure.txt`、`build-<配置>.txt`、`discover-<配置>.txt`、`tests-<配置>.json`、`discovery-<配置>.txt`、`config-<配置>.txt`、`ctest-<配置>.txt`、`comparison-<配置>.json`、`a7-m3-<配置>.xml`、`reviewed-files.tsv`、`targets.dot`、`release-link-comparison.txt`、`release-manifest.json`、`watchdog-pdb-comparison.json` 和 `legacy-isolated-replay.txt`。B、C、H0–H2、002 T05b/T05c、角色日志与 ZIP 及首台实机另有验收。002 T05a 整体继续待 B、C 和实机。
