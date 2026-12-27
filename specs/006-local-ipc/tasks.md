# 006 · 本地通信任务与验收记录

对应[需求](spec.md)、[方案](plan.md)和 [002 T02b](../002-client-architecture/tasks.md)。以下 T、AC 编号属于 006。首轮代码审查后的 R1–R9 方案复审通过。005 代码审查引出的 R10、AC-10 及相关修订已通过独立方案审查。v2 代码复审要求修改。R11–R15、AC-11 和相关修订已通过独立方案复审。第三轮退回的 AC-11 恢复授权限制已通过独立方案复审。第四轮代码审查及主工作区同步复核通过。首次 [T07](#t07-独立验收证据) 和 [T07e](#t07e-独立归因验证) 均为 `CHANGES_REQUIRED`。T07f 定向修正的方案、代码及独立复验通过，[最终 T07](#t07f4-与最终-t07-独立验收)通过第一阶段 A–C。

## 第一阶段 · 交付协议、适配与正常路径

本项只直接依赖 [004 / 002 T01](../004-build-skeleton/tasks.md)。T02–T05 是同一项变更的分层交付。每层只要求已有接口、实现、相应测试源、按需加入构建目标及实施者自查，不以前置步骤尚无的握手、投递或测试为条件。T06 代码审查通过后才由 T07 执行整套 A–C。各层自查不替代验收。保留既有勾选和摘要，仅对应此前交付。v2 复审后的 T06d–T06f 对应第三轮代码审查前的版本。三审退回项按 T06g、T06h 处理，再回 T06。首次 T07 的记录和上轮 T06 勾选仍对应原版本。以下取证中，只有复核原受审程序可先行，新版须先通过对应方案和代码审查。

- [x] T01 · AC-01 至 AC-08 · 前置为 001、002、004 的契约及 006 三份文档齐备。在本清单记录独立方案审查。核对五对角色、消息格式、跨通道状态、时效、清理、隐私和验收步骤。仅本次范围及版本取得 `PASS` 才能进入下一环节。
- [x] T02 · AC-01、AC-03、AC-05、AC-06、AC-08 · 依赖 T01 及 004 已交付并独立验证的工程。修改 `src/core/`、`src/ipc/protocol/` 和对应 CMake、`tests/ipc/`。提交快照、时效、凭据接口和消息方向表。自查对照 004 角色和五组静态端点，核对 14 个用途和纯计数时效样本，不引入 Qt、Windows 到 core。
- [x] T03 · AC-03 至 AC-06 · 依赖 T02。修改 `src/ipc/codec/`、对应 CMake 和 `tests/ipc/`。交付固定头、受限 JSON、进度和快照编解码，独立列出 B2、B3 的固定字节样本。自查正反转换、字段偏移、大小与溢出边界，只依赖 T02 值类型。
- [x] T04 · AC-01、AC-02、AC-04、AC-07、AC-08 · 依赖 T02。在 `src/ipc/transport/`、`src/platform/windows/ipc/`、对应 CMake 和 `tests/ipc/` 交付管道、身份事实、时钟和编号源。自查普通权限、隔离端点、消息模式、原始测试字节双向边界和取消回收的适配测试源，测试工厂不进入生产。不依赖 T03 编解码或 T05 通道。
- [x] T05 · AC-01 至 AC-08 · 依赖 T03、T04。修改 `src/ipc/channel/`、对应 CMake、`tests/ipc/`，交付握手、各角色的接收绑定、请求表、有界邮箱、时效、停止、失效及回调排空。组合已有层并补齐 B、C 的正常用例。自查可独立发现的用例清单、数据来源、断言和资源所有权，所有保护逻辑一并交付。
- [x] T06a · AC-01 至 AC-09 · 依赖首轮代码审查意见。在本目录按需求、方案、清单顺序修订，独立复核下表 R1–R9、[005](../005-process-logging/plan.md) 和 [009](../009-process-integration/plan.md) 的接口边界。记录三份文件摘要及结论。修订版 `PASS` 后才能实施修复。
- [x] T06a1 · AC-02、AC-03、AC-07、AC-08、AC-10 · 依赖 T06a 及 R10 的复现条件。在本目录按需求、方案、清单顺序修订，独立审查第 4、6 节及 B2、B5、B8、C、D1、D2。对照 005、009 的字段、故障映射及职责，记录各自受审版本与接口结论。当前三份文档获 `PASS` 才能实施 v2。无需等待 005 或 009 的运行验收。
- [x] T06a2 · AC-02、AC-03、AC-05、AC-08、AC-10 · 依赖 T06a1。修改 `src/ipc/protocol/`、`src/ipc/codec/`、`src/ipc/transport/`、`src/platform/windows/ipc/` 和对应 `tests/ipc/`。交付版本 2、分类型头长、16 字节扩展、独立随机接口、生产和测试编号源。自查 B2 的独立字节、失配版本、正文和整帧上限、握手及二进制偏移，列出受影响的所有头长及容量计算。通道取号和诊断集成归 T06b。
- [x] T06b · AC-03、AC-04、AC-06 至 AC-10 · 原交付依赖 T06a，联动续作依赖 T06a2。修订 `src/ipc/channel/` 及必要的 `src/ipc/transport/`，在 `tests/ipc/` 补充 B1、B4–B8 受影响的测试源。交付 R1–R6、R8–R10 的状态、期限、回收与诊断修复。按类型分别用 40、56 字节头核对队列预留，落实占位、精确回显和诊断降级。自查逐条列出并发裁决点、终态、计数、场景及清理所有者，核对下文 D 的保护分支，记录交审版本。
- [x] T06c · AC-01 至 AC-10 · 依赖 T06b。按 R7 隔离 `src/platform/windows/ipc/` 与 `tests/ipc/` 的工厂，按需调整 `src/ipc/CMakeLists.txt` 和 `tests/CMakeLists.txt`。补齐 B1、B4、B5、B7、B8、C 测试源及全部失败输出保护。自查生产与测试符号归属、每组预期和断言对象，附修订版完整文件清单和摘要，保留首审基准。
- [x] T06d · AC-04、AC-07 至 AC-11 · 依赖 v2 代码复审记录。独立复核 R11–R15 的三份文档、方案第 3、5、6 节和下列 B、C、D 用例，核对 005 AC-01、AC-05 与 009 AC-05、AC-06、AC-08。记录本版摘要，只有当版方案 `PASS` 后才实施。
- [x] T06e · AC-04、AC-07、AC-09、AC-11 · 依赖 T06d。修订 `src/ipc/channel/` 和 `tests/ipc/`。交付 R11–R13 的接口收口、原子占位及回滚、恢复核验和自动停止，补齐 B7、B9。逐项自查所有者、锁序、回滚与原代不可逆状态，核对 D2 中各次序应有的完成和归还计数，记录接口及改动清单。
- [x] T06f · AC-01、AC-03、AC-04、AC-07 至 AC-11 · 依赖 T06e。修订 `src/ipc/channel/`、`tests/ipc/`，交付 R14–R15 的关闭归因、有界诊断和测试调度，补齐 B5、B7、B9、B10 与 C。自查每端回调数、固定容量及预留位置、D2 和 D4 的饱和与关闭保护路径。附同一版本完整清单和摘要，不能覆盖旧记录。
- [x] T06g · AC-11 · 依赖第三轮代码审查记录。独立复核本次三份文档中 R11 的授权上限、责任归还及 D2 恢复反例，核对首次登记和已放行控制的既有语义。记录受审版本及结论，当前方案 `PASS` 后交实施。
- [x] T06h · AC-02、AC-04、AC-07 至 AC-09、AC-11 · 依赖 T06g。在 `src/ipc/channel/`、`src/platform/windows/ipc/`、`tests/ipc/` 按下列三审记录补正 R11–R14。交付保护实现和 B7 正常路径断言，逐项自查 A、B 两项责任的保留与解除、候选唤醒、停收受理失败、关闭归因及 B7 两端当次诊断。按 D1、D2、D4 次序复核保护逻辑，保留原清单并另附本次完整摘要后交 T06。
- [x] T06 · AC-01 至 AC-11 · 复审依赖 T02–T05、T06a、T06a1、T06a2、T06b、T06c 及 T06d–T06h 交付。在本清单记录独立代码审查，按 A–D 的预期对照代码、CMake、测试、隐私、校验顺序和竞态。D 只审保护逻辑与后续验证方案。逐项复审 R1–R15 和关联回归，当前版本 `PASS` 才移交独立验证。第四轮及主工作区同步版已取得 `PASS`，见审查记录。
- [x] T07a · AC-07、AC-08 · 依赖首次 T07 失败记录。独立审查本次三份文档、第 7 节及 A、B5、C 补充步骤。逐条核对两项严格的总量检查、所有权证据、测试专用入口和链接范围、失败输出及退出码、正常连接结果。记录当前版本，方案 `PASS` 才可实施。
- [x] T07b · AC-08 · 依赖 T07a。限 `tests/CMakeLists.txt` 与 `tests/ipc/`，交付测试私有入口、受限监听器、单独失败检查、原值比较改造和共享连接结果断言。自查 `motedeck_core_tests` 只链接一个入口、发现和筛选不变，按 A 的输出清单核对断言操作数、启动横幅、失败报告、旁路及跳过标记。列出 B5 和 C 的各端点检查位置及预期次数。
- [x] T07c · AC-07、AC-08 · 依赖 T07b。限 `tests/ipc/` 与 `src/platform/windows/ipc/windows_pipe_impl.h` 的测试专用内部观测点。交付 C 分段采样、空白对照、真实句柄和工作线程观察、同进程重复核对。自查采样与断言先后、各类取得及释放、测试监测句柄的归还、首次基线保留及生产编译隔离。附完整改动清单、版本摘要和未解释项。
- [x] T07d · AC-07、AC-08 · 依赖 T07b、T07c。独立复审全部受影响的测试、内部观测点及共享 CMake。核对真实调用未被替换、无生产探针、正常及失败测试仍上报原状态，且两项总量与资源归属同时受验。`code_review_006_resource` 对 `tasks.md 1897CDF1FEC4` 和 35 项文件二审 `PASS`，首审四项关闭。
- [x] T07e · AC-07、AC-08 · 依赖 T07d。独立验证人按 C 补证步骤在新目录用 Debug 和 Release 记录空白对照、两个终点、每类资源及重复结果，并与原二进制可取得的证据对照。逐项证明原差额来源，注明仍缺证的点。归属未定或按受审判据仍有差额时不得报通过。失败时将最小复现交 T07f，不能只凭重运行转绿关闭问题。[首轮取证](#t07e-独立归因验证)结论 `CHANGES_REQUIRED`，[T07f4 定向复验](#t07f4-与最终-t07-独立验收)结论 `PASS`。
- [x] T07f · AC-07、AC-08 · 直接前置为 T07e 首次取证记录，无需等待旧判据通过。按 T07f1–T07f4 依次执行。当前受审版本完成四项并通过 T07e 复验。最终 T07 单独记录。
- [x] T07f1 · AC-07、AC-08 · 独立审查 T07e 实证及本次三份文档。核实两次系统调用的边界、原冷读数保留、同机独立对照、两个终点和跨轮等式、各类归还及失败反例。[独立方案复审](#t07f-定向修正及复验) `PASS`。
- [x] T07f2 · AC-07、AC-08 · 依赖 T07f1。仅在 `tests/ipc/windows_pipe_tests.cpp` 补充第 8 节两个样点、首次固定值、总量与原有逐类断言、五点独立对照和合成反例。在 `tests/ipc/ipc_test_main.cpp` 增加独立对照入口。自查身份、命名、工厂及通信均在两次直接调用之后，时间线容量、阶段次序、快照数和线程归还均匹配。[完整版本摘要](#t07f-定向修正及复验)已交 T07f3。
- [x] T07f3 · AC-07、AC-08 · 依赖 T07f2。独立复审这两份测试源和完整清单，按 C 的补证步骤逐项核对负例、严格等式、失败退出和输出限制。确认没有参数提供扣减值，未清除或重设首次基准，真实管道与四个旧视图、原始传输和 18 条线程都还受验。`code_review_006_resource` 对 `tasks.md 5DDE7D5F553D` 和 35 项文件复审 `PASS`。
- [x] T07f4 · AC-07、AC-08 · 依赖 T07f3。独立验证人用新目录和普通权限重新执行 T07e，对照原始失败和本次 C 补证逐轮登记双配置的原始读数、逐段比较、归还及输出结果。[定向复验](#t07f4-与最终-t07-独立验收) `PASS`，两个阶段分别核对并测得一致增量，两个终点及跨轮固定值通过。
- [x] T07 · AC-01 至 AC-11 · 首次依赖 T06，复验另须 T07a–T07f 完成。由另一位未参与本项实施或审查的 Sol 用受审版本和独立构建目录对最终受审版本重跑完整 A–C，含新构建和输出检查、B5 及 C 补证步骤。[最终验收](#t07f4-与最终-t07-独立验收) `PASS`，已回填 002 T02b。后续四进程联调和第二阶段分别随对应任务验收。

## 第二阶段 · 异常、修复与回归

直接前置为本项 T07 通过及 [002 T11](../002-client-architecture/tasks.md) 第一阶段联调完成。T08–T10 分别提供下列上级任务的通信证据，无需等待上级第二阶段任务本身完成。对每项测试扩展、修复或构建变化，先同步受影响的规格、方案与任务，留存最小复现与通过条件。每项沿用 T01、T06、T07 的独立审查与验证流程，缺陷修订后重跑对应 D 用例及受影响正常路径。

- [ ] T08 · AC-01 至 AC-05、AC-07 至 AC-11 · 依赖上述共同前置，归 002 T13。扩展 `tests/ipc/` 的 D1、D2，交付身份、握手、跨通道登记、进度、登记回滚、恢复迟到、诊断编号及饱和、协议异常样本。逐样本确认无非法交付、旧代不影响新状态且敏感字段零命中。
- [ ] T09 · AC-04 至 AC-07 · 依赖上述共同前置，归 002 T13、T15、T16。扩展 `tests/ipc/` 的 D3，交付时钟、外部失效及容量竞争样本。确认只通知本代一次、无补发。与 002 T06、T08 的业务联调另记。
- [ ] T10 · AC-02、AC-04、AC-06、AC-07、AC-08 · 依赖上述共同前置，归 002 T13、T17。扩展 `tests/ipc/` 的 D4，交付绑定中停收、断管与销毁样本。按完成、取消、关闭及归还计数验证，未确认不放行下一轮。真实进程恢复由 002 T17 另记。
- [ ] T11 · AC-01 至 AC-11 · 依赖 T08–T10。在本清单核对各项复审及修复结果，以同一受审版本重跑 A–D 并记录复现和回归。通信证据齐全后才关闭 006，整机回归仍归 002 T18。

## 验证方法

### A · 双配置构建和发现

实施后从仓库根目录执行 [004 验证 A](../004-build-skeleton/tasks.md) 的环境准备和配置命令，将独立目录前缀 `t01-` 换为 `t02b-`。沿用 `QT5_ROOT`、可选的 `MOTEDECK_GTEST_ARCHIVE`、VS 2022 x64 v143 和 `BUILD_TESTING=ON`，在该会话继续下列 PowerShell 命令。第二阶段同一筛选应含 D 组。发现为空、缺少所列必需用例、跳过、超时或断言失败均不通过。

```powershell
$filter = '^core\.(PipeValidation|PipeCodec|PipeSession|PipeLifetime|InputFreshness|VoiceDeferred)\.'
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    if ($LASTEXITCODE -ne 0) { throw "$mode 构建失败" }
    ctest --test-dir $build -C $mode -N -R $filter
    if ($LASTEXITCODE -ne 0) { throw "$mode 发现失败" }
    ctest --test-dir $build -C $mode -R $filter --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode IPC 验证失败" }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode 全量回归失败" }
}
```

核对四入口及三个原测试组仍满足 004。检查编译、链接和 Release 文件清单，记录 `motedeck_ipc.lib`、四程序的大小与 004 同环境基线差值、新增导入及原因。无基线时记录当前值及未比较原因，不能写成增量为零。禁止把真实身份写入源码、样本或输出。测试不接触硬件、配置、系统动作或语音服务。对照编译对象、链接行和 `dumpbin /linkermember:2` 的生产库符号，确认无外部可调用的自选管道或映像构造器。随机命名与测试映像策略仅由测试目标编译。A–D 的成功和失败输出只允许受控用例名、阶段、枚举、布尔和计数。身份、路径、令牌、实体、原始编号、帧、按键及完整对象先在内存内比对，再断言布尔结果。不得让 GoogleTest 展开原值、容器、指针或系统错误文本。用合成标记核查诊断和测试输出，失败报告只给命中总数。

**首次 T07 后的构建与输出回归。** 沿用首次独立验收的工具链、命令和额外证据检查，换全新目录，保留原目录及原始日志。核查两配置的核心测试入口、链接行、归档版本、生产库及测试程序符号。确认只有测试目标带观测器、合成入口和测试工厂，生产库无测试依赖。对比四入口及静态库的大小与导入。用 `ctest --test-dir $build -C $mode -N`、上文筛选和全量运行逐名比对已发现的 20 个 IPC 及全部 47 个既有用例。后续独立增项另列，不能用新用例抵缺项。空白对照、随机源对照及专用失败检查均不在常规发现清单。两配置均要完成，记录每条命令的退出码和失败点。

对每个配置的 `$build/tests/$mode/motedeck_core_tests.exe` 直接检查原生 `--gtest_list_tests` 和各 IPC 用例的标准输出与错误流，并用 `ctest --test-dir $build -C $mode -R $filter -V --output-on-failure --no-tests=error` 复核被测程序输出。逐行确认受控字段，尤其核对启动行、失败位置、合成实体、管道名、样本、指针、绝对路径及原始编号。另以唯一参数 `--motedeck-ipc-output-probe` 单独启动同一程序，必须仅运行 `IpcOutputProbe.RestrictedFailure`，按方案第 7 节依次出现四个不同失败位置、一个失败用例、零跳过及退出码 1。任一原值出现、缺失预期失败、发现混入该用例、空输出、崩溃或超时均判 A 失败。检查完整原始输出后仅记录受控统计，不能靠忽略某一输出流或先删行得到零命中。

### B · 第一阶段正常 GoogleTest

| 步骤与拟用测试 | 数据与预期 |
| --- | --- |
| B1 · `PipeValidation.AllowedPairs`、`VoiceDeferred.FiveChannels` | 独立列五组端点，核对 004 查询。用可控身份及编号源依次验证 `Offer`、`Accept`、`Ready`、`Confirm`，双向均先用 1、2，有业务的方向再以 3 开始，最终新值正确回显。独立记录每次工厂调用、打开端、握手类型、双方的原值相等性及首个业务帧。逐通道断言顺序、次数和允许方向，不能只枚举协议表。分别从 Widget 发送 `GetStatus`、`QueryService`，逐项核对答复的实际布尔值、规定方向、请求号及唯一完成。观察五条通道及全部打开请求，没有第六条等待、语音探测或消息。 |
| B2 · `PipeCodec.HeaderAndControls`、`PipeCodec.Progress` | 按偏移独立构造 v2 基础头、四步握手及每种控制的字节和具名值。业务请求和答复使用从 `00` 到 `0f` 的 16 个递增字节作扩展，逐字节核对偏移 40–55。两类空对象查询各为 58 字节，偏移 4 的正文长度为 2，偏移 56 为左花括号。握手、进度和快照仍在偏移 40 开始正文。用超过 2 的 53 次方的请求号确认不丢位。两种心跳各 192 字节、连头 232。偏移 32、64、96、128、160 的探测号分别填 Service 的 2、3、5、0、0 及 Receiver 的 0、0、0、7、11。不适用槽全零。取 `sentAt=1000`，含无待办、起点 900 与期限 950 的合法超期、期限 1100 三种情形，逐字段对照，确认不代答、不换槽。 |
| B3 · `PipeSession.BindAndDeliver`、`PipeCodec.CompleteSnapshot` | 用 64 个合成小写十六进制字符作实体键。两方向的 `BindStream`、`Bound` 各为 3。快照序号 4、5、6。先用已拦截的 `0224`、按下版本 7，再用当前版本 8 的双键，`0041` 无冲突且按下版本 8，`0224` 仍为已拦截且按下版本 7。最后全松开。负载依次 32、44、20 字节，连头 72、84、60。每帧整份交付一次。 |
| B4 · `InputFreshness.SourceTicks` | 假频率 1000，采集计数 10000，写队列、业务队列、模拟执行前分别取 10010、10020、10030。用传输替身和同一份快照依次经过真实发布、编码传输、收方邮箱和模拟消费。分别观察两端时钟检查及最终消费检查，三处均有效且读取的原始计数仍为 10000，松开前让时钟经过一秒且无新帧，核对凭据继续放行、失效次数为零，再以新采集时刻松开。 |
| B5 · `PipeLifetime.OrderlyStop`、`PipeValidation.SafeDiagnostics` | 续 B3，由 Service 发序号 4 的停止，Receiver 回序号 7 的清理确认，撤销登记并关闭。按端点记录一次封锁、一次失效通知、每个受理请求一次完成、最终一次关闭。以新代重新绑定，序号从 1 开始。逐一核对两个查询、登记、绑定、停止和撤销。每次交换的两端各有一次请求和一次回复诊断，各自在就绪后、断开前按请求再回复的顺序，四条 `channel, initiator, requestId, traceId` 全部相同。核对合法否定答复和早到答复仍按原值关联，跨请求独立取值。握手、协议拒绝及单向事件不带关联组。按下文双端关闭步骤核对正常断开、各一次最终通知及独立收发清单与关闭汇总一致，核实诊断和测试输出合成内容零命中。005 的本地 `span` 由 T02c 适配。 |
| B6 · `PipeSession.RegistrationLifecycle` | 三个后台角色各持一个独立协调对象。ServiceHealth 登记后建立 ReceiverControl，绑定后接入 ReceiverHealth。送两种进度，重连一次 ReceiverHealth，旧许可失效，新连接继续原代次，控制端不重绑。再按 B5 释放，登记和许可均清空。只通过实际编码的消息关联，不给 Watchdog 直接预置登记。 |
| B7 · `PipeSession.ReleaseUnregistered`、`PipeSession.ReleaseBeforeRegistrationWrite`、`PipeLifetime.CancelOpening` | 依次覆盖预留后直接停收、尚未就绪的提交未受理、受理后正常关闭先于首次写、首次明确拒绝。拒绝分支以 Watchdog 本次无法核实候选 Receiver 的合成证据得到合法拒绝，不向 Service 填入答复。先排尽上次撤销诊断，记下两端各自的条数。发起本次登记后，持续分派两端直至 Service 完成一次且各端恰好新增一对请求、回复诊断。覆盖 Watchdog 回包在两端分派之间到达的顺序。只取本次新增记录，按 B5 互验四条关联组并对照线上本次 `RegisterReceiver` 与 `Registered(false)`，不可仅取各端末两条。利用可控调度在写前交回线程，不制造断管。未受理无完成，受理各一次 `NotSent` 或 `Replied(false)`，由替身先核实本地清理，在完成回调中撤除为 `Busy`。回调退出并归还完成槽后原凭据撤除一次，远端撤销为零。各分支均保留同一 Service 协调对象，分别换实体、换已退出的 Receiver 实例，在新预留上重用旧凭据应返回 `Invalid`。必要时重建已关闭的健康连接。核实能完成 B6 全程，包括登记、绑定、两种进度、健康重连、同代停收、撤销和清理。再次预留成功本身不足以通过。另以成功登记分别在握手期间和就绪已发生但尚未投递时停收，前者返回 `OpeningCancelled`、本端就绪与失效及停止写均为零，后者有同代停止及一次失效。已登记不能本地撤除。 |
| B8 · `PipeValidation.TraceAcrossReconnect` | 关闭 Settings 连接 A 后重新打开 B。替身让 A、B 的首个查询取得相同请求号，分别给出不同的非零诊断编号。逐轮核对线上请求和答复及两端各两条诊断，四条仅在本轮相符。仅保留 A 发起端的一对与 B 答复端的一对，验证三元组相同而诊断编号不同。恢复同轮两端则精确一致。006 只交付以上值及顺序证据，005 另验残缺或同号多段均不拼接，009 另验实际日志。 |
| B9 · `PipeLifetime.StopUnboundOnPermitLoss` | 两端均已握手，Service 从未调用 `bindStream`。分别在 Service 尚未分派和已经分派 `onReady` 时正常关闭 ServiceHealth。保持控制传输可用，不提交任何控制命令。仅 006 自动写一个序号 3 的 `StopStream`，无绑定写、无绑定完成。Receiver 确认清理后仅一次内部停止完成，双方各一失效、各一清理。原登记仍未核实，不能重新预留。另在已放行后仅关闭健康端，确认无自动停收且新快照仍可交付。 |
| B10 · `PipeValidation.UnavailableTraceOnQuery`、`PipeValidation.DiagnosticSequence` | 同一 Settings 连接完成正常、无编号、无编号、正常四次查询。首尾各有两条合法关联记录，中间每端恰好两条原格式降级，无编号、无错误码、无重复，无回复成功关联。每端连接成功在前、正常断开在后，四份业务答复各完成一次。另在外部调用方可见的头文件上以编译期访问检查确认不能调用登记结算、远端清理和恢复决定入口。 |

**双端关闭步骤。** B5 和 C 对每个正常关闭的端点对先等最后一帧的双方写完成、受理及预期诊断均已交付。用测试传输在取消与回收入口设置有界同步点，双方均已进入本端关闭才允许任一端释放管道，随后仍执行真实取消和回收。先退 ReceiverHealth，再撤销其所依赖的登记。共享检查逐端断言首条且仅一次 `Connect / Succeeded / None`，无系统错误、无关联组、一次 `Disconnect / Succeeded / None` 和最后一次 `onClosed`。核对两轮控制和重连前后的全部健康端点，不能只断言事件名。最后一条断开诊断须先于最终通知。不靠两条 `close()` 的调用先后、睡眠或屏蔽异常断言。同步超时判失败并解除等待，走正常回收。单方先断的相反次序按 D4 另验。

### C · Windows 本地管道

`PipeValidation.LocalWindowsPairs` 在普通用户进程内使用随机测试命名空间和真实双工管道。以实际 API 取得双方 PID、创建时间、令牌和登录会话，只断言匹配，不打印值。测试工厂仅将角色预期映像绑定到该测试程序，生产映像表另用合成事实核对。保留真实 DACL 和最小读写权限，核对客户端实际切换到消息读取模式，禁止用泛化写权限绕过失败。连续发送不同长度的测试消息，两个方向都逐条核对读取边界、长度及次数。

以 B1–B6 的正常收发和计数作为对照，使用真实时钟和新鲜采集值组合五组角色，三个后台通道在同一轮内联动，至少完成两轮不同的预留和绑定，每轮核对握手、查询答复值、两类进度、双键及全松开、停止、诊断和回收。从生产编号源取得非零诊断编号，按 B5 核对两端一致且新请求独立取值，未发生无编号降级。单独重连 ReceiverHealth，旧许可作废且无控制重绑。保留旧进度视图，归还容量，完成撤销并在 `waitClosed` 返回后、释放旧视图和销毁会话对象前确认关联进程句柄已释放。两个方向分别核对原始消息的完整字节及实际消息模式。沿用 B5 的双端关闭步骤，测试同步点不能替代真实系统调用。等待有界，所有者释放后按方案第 8 节核对通信前实测总量、线程冷起点及每类归还，同名测试端点可再次创建。不访问生产管道，不启动四个真实入口。T02c 另验四映像和进程间的实际权限。

**C 补证和复验步骤。** 两种配置、普通权限、受审版本的每一轮分别留存下列证据。T07e 取证可独立构建两种配置并只运行对照和 C，不能代替 T07 的完整 A–C。首次 T07e 的 13 点实测与旧判据见[原记录](#t07e-独立归因验证)。以下按方案第 8 节用于 T07f 及最终 T07，独立验证按完整条件裁决。

1. 核对[首次 T07](#t07-独立验收证据)和[原 T07e](#t07e-独立归因验证)的受审清单、冷启动失败、独立对照和逐项归还。保留原始冷启动未预先调用随机源的 13 点记录，禁止按新判据回填旧结论。
2. 每配置重复原空白 `--motedeck-ipc-count-control` 和原失败输出检查，另用唯一参数 `--motedeck-ipc-rng-control` 在干净环境启动三个全新进程。都在同一台机器的同一登录会话、相同受审二进制和受限监听器下进行。随机源对照分别只运行一次 `IpcRngControl.ProcessInitialization`，五个有效样点和 50 条逐类记录，无 IPC 或会话线程，快照各累计 1–5 次并全部归还。重复两点总量不变。核对第 8 节的合成反例确实拒绝，整体退出码 0。三种独立入口还各按 T07e 所列继承分片条件单跑，按同一标准核查执行次数与结果，禁止空跑成功，正常发现不得混入任一独立项。
3. 每配置以 T07e 命令在三次全新 CTest 进程中各运行一次 `core.PipeValidation.LocalWindowsPairs`，再直接以 `--gtest_filter=PipeValidation.LocalWindowsPairs --gtest_repeat=3` 在同一新进程运行三轮。每轮均须有 15 个有效样点和 150 条逐类记录，依次为冷起点、主线程调用后、辅助线程调用且已归还后、真实命名后、五对原始传输分别析构后、两轮各一次五通道打开和健康重连、`WaitClosed`、`ScenarioDestroyed`。核对三个专用入口以外的原生发现、输出、跳过及实际执行次数。每轮 C 用例必须成功，CTest 和直接运行均退出 0。
4. 逐配置核对每个独立进程的首轮。用本进程原值计算“主调用后减冷起点”和“辅助线程归还后减主调用后”的两项句柄变化。两项都不得为负，线程变化都为零。三个独立随机源对照的两项结果必须逐项相等，三个 CTest 进程及同进程三轮中的首轮也各自与之逐项相等。额外以总增量相同、两项分配不同的合成计数核对比较规则能拒绝。不得用历史差额、跨进程绝对数、合计或平均数替代。检测到新的来源、增量与本机既有归因冲突或任何证据不全，保留失败并补证。
5. 每轮真实命名后、各对原始传输销毁后以及两个终点的句柄数均与本进程首轮 `WorkerRandomReady` 相等，线程数均与首轮 `ColdStart` 相等。第 2、3 轮从起点即满足上述等式，前两段各自零增长。每个终点都实际留有四个失效视图，`WaitClosed` 时会话对象仍在。对应本场景每轮各终点的取得和成功归还数均为管道 33，唤醒、连接、读、写事件各 28，进程证据 30，令牌 58，映像文件 60，线程监测 18。两个终点线程快照分别累计 14 和 15。工作线程 18/18 已退出，失败、在用、重复及观测错误均为零。两个新增采样点不能出现受测资源。任一处偏差、随轮增长、失败后重跑才相等或只核对进程总量均不通过。
6. 每份记录写明版本、配置、轮次、是否独立进程、采样阶段、句柄总数、线程总数、各类取得及成功释放数、失败数、在用数及证据位置。生产和测试的句柄值、地址、线程号、进程号及调试器原始转储均不得写入验收记录。对照首次两处差额分别给出归因依据及修正前后结果。

### D · 第二阶段故障与边界

下列为独立用例组，每组按注入点拆分，使用假时钟或可控写完成顺序，避免等待真实业务超时。每次记录接收的方向序号、在途数、完成类型及计数、失效次数、关闭次数和清理后的容量，以合成值比对后只保留允许的测试结果。

| 步骤与拟用测试 | 注入与预期 |
| --- | --- |
| D1 · `PipeValidation.PeerMismatch`、`PipeValidation.ForbiddenDirection`、`VoiceDeferred.RejectCommands` | 逐一改变用户、登录 SID、会话号、提升状态、PID、创建时间、映像、实例登记、角色或方向，再测查询失败、名称冲突、越权和语音类型。非法业务投递为零，候选不得替换现有实例。 |
| D1 · `PipeValidation.HandshakeOrder` | 在四步的每个期望位置改放业务帧，尤其在 `Accept` 后紧接请求而缺少 `Confirm`。再测错值、旧确认、超时和重复握手。受测候选端均不就绪、不缓存、零业务、零输入取消。暂停本端最后一步，就绪前本地提交返回 `NotReady`。只完成 `Ready` 写不能使创建端放行。恢复合法顺序，紧随正确确认的序号 3 请求只交付一次。另以身份合法的对端在最终就绪复核时恰好达到握手期限，候选失败原因为 `Timeout`，无就绪。 |
| D1 · `PipeCodec.VersionAndHeaderSize` | 在各握手位置分别注入 v1 和未知版本，再在运行中注入错版。核对候选不就绪、运行端关闭、不降级。请求或答复缺扩展、少一个字节、把扩展计入正文、事件或握手多扩展、正文超类型上限、1009 字节业务体、整帧 1065 及长度字段全 1 均拒绝，无关联及业务交付。核对 58 字节空查询及占用 56 字节头的回答按完整帧计费和归还。 |
| D2 · `PipeCodec.RejectMalformed`、`PipeSession.IgnoreRetired` | 错版、短头、半帧、超限、尾字节、重复字段、非法整数、错页、未知或重复用途、结果缺失或为 4、按下版本高于当前、已拦截版本为零、数量 15 或与长度不符。当前损坏流不能交付半帧或空帧。另测旧连接、旧目标、重复序号、同号请求、孤立答复和旧停止。旧消息不改活动业务，随后合法新帧仍能投递。 |
| D2 · `PipeCodec.InvalidProgress` | 对 B2 逐项改变槽位、阶段、保留位、实例、代次、探测号全 1 或倒退、零及超范围 QPC、`sentAt` 倒退和未来 1、2 tick、待办仅一项为零、起点晚于采样或期限早于起点。应接受相同探测号和未来 1 tick。旧代不更新进度，非法当前进度关闭对应健康连接，不能取消控制输入。 |
| D2 · `PipeSession.RegistrationRaces` | 续 B6。先无登记接入，再注入登记拒绝、回复遗失、提交或写前预留实体不一致、服务实例变更。断言不放行新绑定。接着分别在握手、就绪、心跳排队时撤销，检查旧许可和迟到进度无效。撤销失败仍就地清理，不得覆盖未核实登记。恢复同代后再换代，迟到旧撤销和旧答复不能清除新登记。单断健康连接前后，控制端重复绑定和取消均为零。 |
| D2 · `PipeSession.RegistrationOwnership` | 让两个健康端点竞争首次登记和本地撤除。再分别注入写已提交后失联、超时、迟到肯定、撤销拒绝及恢复登记未发或被拒。确认仅一份终态，`Unknown` 及恢复记录不能本地解除，同代撤销成功且本地清理完成或由 002 T10 核实前禁止替换。外来、重复、旧版本凭据不能解除当前预留，强制下一轮取到相同数值也无效。 |
| D2 · `PipeSession.RegistrationRollback` | 首次登记、恢复和撤销分别在协调占位后、插入请求表、加入发送队列和公布前模拟失败。核对无完成、无写出、无线号消耗，槽、条数及字节恢复，其他占位不动。原资格仍有效时允许再提交，首次未受理也可走 B7。并发作废先赢不得恢复资格。已受理后断开则仍结算一次。 |
| D2 · `PipeSession.RecoveryReplyOrder` | 完成绑定再断 ServiceHealth，保留原控制流。用受信所有者替身在新健康连接对同一实例授权恢复。正例确认登记换版且不重绑。分别在写前及已写等答复时封锁、关闭控制或作废视图，前者一次 `NotSent`、后者一次 `Unknown`。保留原责任，不得恢复授权。占位、待回收写或完成槽尚在时核实清理应失败。排空后重新核实清理，再交付原号同一扩展的迟到 `Registered(true)`。覆盖核实先于新恢复占位和清理后重新预留两种次序，活动登记、成功计数及新代变化均为零。另令 A 的原控制一直放行，B 恢复写出后分别超时、失联。一次 `Unknown` 并排空后，在就绪的 C 上重新授权应为 `false`，再试登记及普通撤销均 `Invalid`，零新写、零完成。复查迟到的 B 肯定答复、健康换版和就地停收后仍保留 A、B。替身仅取得一项清理证据时不得提交核实，新预留仍失败。两项均核实且本地满足第 3 节全部条件后才一次解除。对照恢复 `NotSent` 和有效 `Replied(false)`，各仅保留 A，原控制仍放行时可按新证据再授权。 |
| D2 · `PipeSession.BindingPermitOrder`、`PipeSession.ReplyDeadline` | 在登记作废与匹配 `Bound(true)` 交错处逐一固定胜者。作废先赢无瞬时放行且同代停止一次，放行先赢单断健康仍可交付。将入站限额降至一，答复排队后原槽仍占用，重复答复无效。分别在 5 秒前、正好及之后提交，后两者撤下、不占序号、无发送诊断。验证重复号、孤立答复、晚到进度及停收在途帧均不增加受理数。 |
| D2 · `PipeLifetime.PermitStopOrder` | 分别在等待接入、最后一次握手、B9 的两个就绪位置、绑定排队和写后关闭 ServiceHealth，控制端不发送其他唤醒。未就绪自动取消，零失效、零停止。已就绪时分别让显式请求或自动停止先赢，再注入重复唤醒、迟到就绪、槽归还和迟到确认。仅首个句柄完成一次，另一方合并，除明确新号复核外无第二个停止。等待接入时不启动对端，另分别让握手读、写待决。冻结时钟，只作废许可并唤醒，即使轮询仍为待决也须取消并排空，零就绪、零失效、零停止写。再测接入提交前已经作废，不提交接入。 |
| D2 · `PipeValidation.DiagnosticOrdering` | 先交付回复后完成请求写，核对本端诊断仍先请求后回复。交换合法否定的登记、绑定、撤销及清理答复，再试写失败、短写和取消。只核对真实完整发送的关联，合法否定按两端各两条，未发送和协议拒绝均无成功关联，关闭计数等于独立受理清单。 |
| D2 · `PipeSession.TraceUnavailable` | 控制发起端编号源依次返回失败、全零、与另一在途请求冲突、可用值，确认第四次成功且不额外取号。另试四次均失败、全零或冲突。用隔离的占位表填满 85 项后复核无空位路径。核对查询、自动停收、显式停收及新号复核。全零仅在请求和匹配答复中保留，正常结算，无 `ipc.request/reply` 引用，双方各一次 `CorrelationUnavailable / Failed / TraceUnavailable` 且无附加字段。未发出无该通知。恢复后下一新请求可正常关联，所有占位在写及终态回收后归还。 |
| D2 · `PipeSession.TraceEchoMismatch` | 在同一 Settings 连接上交换两个在途查询答复的扩展。另对登记、绑定、撤销和停止逐项注入更改一字节、非零改零、零改非零。原请求在途，验序后无受理、无成功诊断、无放行或清理确认，拒绝诊断不含头字段。再送原号、原扩展且序号连续的有效回复，仅完成一次。另让期限届满，结算一次 `Unknown`，核对原责任、停收及迟到回复无效。 |
| D2 · `PipeSession.TraceLifetime` | 暂停写完成，让匹配回复先到，检查业务可结算、取值占位尚在、诊断后按因果顺序交付。首个停止结果未确认且完成槽归还后再提交新号查询，分别覆盖未写答复被取代和旧答复晚到。新请求使用新编号，普通及自动答复不自行取号。写取消、诊断容量耗尽和关闭后不漏占位、不出现孤立回复诊断。 |
| D2 · `PipeValidation.UnavailableTraceBacklog` | 按下文饱和步骤暂停、恢复 Watchdog 分派，实测普通诊断满载时的零号降级计数、顺序、有限分派、关闭与再次等待。 |
| D3 · `InputFreshness.Boundaries`、`PipeSession.InvalidateOnce` | 同 B4 分别试年龄 999、1000、1001 和未来 1、2 个计数，预期有效、有效、无效、有效、无效。另试相同时间、倒退、无频率、跳号、回绕前、迟到松开和已交付值执行前过期。由解码器或消费者报告失效，检查旧值立即不可用、同代只取消一次，旧凭据迟到不影响下一代。 |
| D3 · `PipeSession.MailboxCapacity` | 分别调低发送、接收及下游队列的普通条数和字节上限至首次溢出。普通参数错不封锁，当前完整快照损坏或无法交付必须封锁。暂停消费者让独立失效通知、请求完成和关闭同时就绪，恢复后确认未重复、未丢失、所有容量归还。 |
| D3 · `PipeLifetime.InvalidationOrder` | 在快照编码后提交前和写提交后分别封锁，核对未提交零写、已提交至多一份在途。暂停已计入的外部失效调用，跨越最后一次排空再放行。期间关闭不能返回 `Complete`，放行后仅一次失效、最后一次关闭，旧凭据无唤醒能力。 |
| D4 · `PipeLifetime.StopWhileBinding` | 分别在绑定写前、已提交写、等候答复、拒绝或超时后停止。未发出的绑定仅一次 `NotSent` 且停止序号 3，已提交且成功写出但未确认则一次 `Unknown` 且停止序号 4。拒绝只完成一次 `Replied(false)`。拒绝及超时各自动发一次停止。排入迟到绑定确认及超龄在途松开，确认验序后无投递，不能阻止停止。 |
| D4 · `PipeLifetime.StopConfirmation` | 用测试限额把普通请求槽和普通发送容量各降至可容纳一份绑定，暂停写出后用唯一绑定占满。此时仍能受理停止，不借用非法的第二份绑定。另在 Receiver 已有一份在写快照时核对停止应答的预留容量。重入停止返回 `Busy`。先回 `clean=false`，另测写出后响应超时及旧确认晚到。结果各为一次明确否定或不明，保持封锁。新号查询只能匹配新应答，清理仅发起一次。完成槽归还后重复成功停止返回 `AlreadyConfirmed`，无新写。分别在显式和自动首次停止时模拟无旧占位且新项分配失败。若已预留全部资源则核对正常受理，否则须封锁并异常关闭，清理仍未核实，未受理项无句柄、无完成。显式路径返回 `Closing`，自动路径不可滞留在 `Stopping`，两者都不能以 `Busy` 合并不存在的请求。 |
| D4 · `PipeLifetime.CleanupDeadline`、`PipeLifetime.RetiredPermit` | 分别在首个停止受理后 3999、4000、4001 毫秒报告成功，让工作线程迟醒、首答排队未写。首答依次为真、假、假，后两项允许新号查询为真。另测界限前先明确失败后成功，首答保持假。持有已退役进度视图和在用读者时先阻止最终回收，读者退出后仅持旧视图不阻止完成，旧视图不能保活真实进程句柄。 |
| D4 · `PipeLifetime.CancellationRace`、`PipeLifetime.ChannelIsolation` | 在连接、读、写和停止确认期间分别断管，穿插邮箱满、外部失效、取消与正常完成竞态、重复关闭及旧唤醒。每个就绪控制端点失效通知 1 次，未就绪候选 0 次，每个受理的本地请求完成 1 次，每端关闭 1 次并最后送达。持有一个容量凭据时等待超时仍保留对象，归还并排空回调后完成，剩余句柄、线程、未消费通知均为零。阻塞单通道时其他通道仍可交付。 |
| D4 · `PipeLifetime.DisconnectReason` | 与 B5 反向安排。先让一端正常关闭并释放管道，另一端在未主动关闭时观察真实断管。前者成功，后者一次 `Disconnect / Failed`，保留实际原因与适用的错误码。再分别注入身份、协议、超时及容量故障后调 `close`，首因不得改成成功。候选失败只发一次 `Connect / Failed`，无成功、断开及输入失效。两端各一次最终关闭。分别让 `GetOverlappedResult` 正常完成、因本端预期取消返回 `ERROR_OPERATION_ABORTED`、报告真实回收故障。前两种不误报，后者须使原本正常的关闭失败并保存适用错误码，已有失败时保留首因。 |

**D2 饱和步骤。** 以 ServiceHealth 的两个独立协调对象完成握手并分派连接成功，随后只暂停 Watchdog 的消费者，保持两个通信线程和 Service 分派。每轮经真实协议预留、登记、在未打开控制时撤销，确认并归还本地清理及完成槽。每轮两次请求均等答复写回收后再继续，不能直接填诊断容器。

1. 连做 16 轮有效编号。Watchdog 每轮两次受理、两次完整答复写，共 64 条普通诊断。接着做 33 轮全零扩展但均正确回显的请求，共 66 条应交付的降级诊断，零关联记录。确认消费者暂停没有阻止 49 轮业务结算。
2. 只放行一次 `dispatchPending`，最多 64 次回调，先交付前 64 条普通诊断。再暂停该消费者，完成一轮有效编号交换。等双方完成业务收发，只复用 B5 的取消与回收同步点。不要等待 Watchdog 的诊断分派，保留其待交付项进入关闭。管理线程短等必须返回 `Timeout`，对象及全部通知仍保留。
3. 恢复分派，不再送新业务。核对先前 66 条逐次降级、最后 4 条正常关联、一次 `Disconnect`、最后一次 `onClosed`。降级原格式逐项核对，每轮分派均有上限。最终 Watchdog 受理请求及完整答复写各 100，Service 收到 100 个唯一完成，双方各 66 条降级，重等返回 `Complete`。另在仅余尾数时关闭，核对无后续普通诊断也能排空。

故障注入仅使用隔离测试进程、合成数据、记录型业务和诊断替身。每个案例的失败输出只给测试名、阶段、预期与实际计数及封闭错误码，禁止直接打印输入缓冲、结构体、身份或路径。所有 D 组及修复逐一复验 B、C 的受影响流程，最后按 A 全量运行。

## 独立审查与验收记录

每轮追加范围、版本、日期、人员、结论、问题和证据。未提交版本按基准提交、文件清单及对应 SHA-256 前 12 位识别，审查记录单独追加。独立审查结论只用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。需修订时回到最早受影响步骤，阻塞时记录解除条件，复审只对该版本有效。设计者、实施者不自批。代码审查人不参与本项设计、方案审查或实施。验证人须独立于本项设计、实施和审查。

| 范围与版本 | 方案独立审查 | 代码独立审查 | 另一位 Sol 独立验证 | 问题、阻塞与复核 |
| --- | --- | --- | --- | --- |
| 006 / 首轮，2026-12-27，基准 `cd2a5d9`，`spec.md 86F0002866AB`、`plan.md 10A68F68C090`、`tasks.md D93BD94947F2` | `review_006`，`CHANGES_REQUIRED` | 未进入 | 未进入 | 六项意见见下表 |
| 006 / 第二轮，基准 `cd2a5d9`，`spec.md DA97026AE316`、`plan.md CB5099BDFE6F`、`tasks.md D104CEF2F622` | `review_006`，`PASS` | 待实现 | 待验证 | 六项修订关闭。004 入口及 005 关联边界通过复核。 |
| 006 / T02–T05 隔离实施，基准 `e2f511f`，见下列交审清单 | 沿用第二轮 `PASS` | 待 T06 独立审查 | 待 T07 独立验证 | 实施者双配置语法与静态检查通过。尚未运行正式构建及 A–C。 |
| 006 / 首轮代码审查，2026-12-27，基准 `e2f511f`，下列交审清单及 `tasks.md E917EE61B446` | 沿用第二轮 `PASS` | `code_review_006`，`CHANGES_REQUIRED` | 未进入 | 见 R1–R9。退回契约设计，保留首轮实施记录。 |
| 006 / 首轮代码审查后修订，基准 `e2f511f`，`spec.md 0F15465E4E13`、`plan.md 5D277C1DA13B`、`tasks.md EF3977BA29AD` | `review_006`，`PASS` | 待 T06b、T06c 实施后复审 | 待 T07 | R1–R9 及 005、009 接口边界通过复核。 |
| 006 / 诊断联动前阶段，基准 `e2f511f`，`tasks.md 63673FB91783`，见下列阶段快照 | 沿用 R1–R9 已审范围 | 实施中 | 未进入 | 005 审查发现重连同号误配，回到 R10 设计。 |
| 006 / 诊断联动修订，基准 `e2f511f`，`spec.md 6B82F3816E2F`、`plan.md 76AAE18F9B6B`、`tasks.md 6B0D1CDB56FA` | `review_005_006_009`，`PASS` | 待联动实施后 T06 复审 | 待 T07 | 同轮 005 为 `82144341713E` / `4243F24CA42E` / `913C940F6C97`，009 为 `59BE57A82E91` / `778AE68A2485` / `D8F566EA308C`。复核了分类型头、原样回显、零号降级及两端配对责任。 |
| 006 / v2 实施交审，基准 `e2f511f`，见下列最终实施交审清单 | 沿用 T06a1 联动 `PASS` | 待 T06 独立代码复审 | 待 T07 | R1–R10 实施者语法和静态自查已完成。 |
| 006 / v2 代码复审，2026-12-27，基准 `e2f511f`，下列 v2 清单及 `tasks.md 217FB02FE110` | 沿用 T06a1 范围 | `code_review_006`，`CHANGES_REQUIRED` | 未进入 | 见 R11–R15。R3–R6 核心路径、R7 工厂及 R10 帧与正常回显已核对，不代表整体通过。 |
| 006 / v2 代码复审后修订，基准 `e2f511f`，`spec.md 5EA97D93106A`、`plan.md 6EB8DCF87493`、`tasks.md 8C9768C6747C` | `review_006`，`PASS` | 待 T06e、T06f 实施后复审 | 待 T07 | R11–R15、AC-11 和 005、009 事件及调用边界通过复核。 |
| 006 / R11–R15 实施交审，基准 `e2f511f`，见最新交审清单 | 沿用 T06d `PASS` | 待 T06 独立代码复审 | 待 T07 | T06e、T06f 实施者语法与静态自查完成。 |
| 006 / 第三轮代码审查，2026-12-27，基准 `e2f511f`，下列 R11–R15 清单及 `tasks.md 3F0F0F10CD98` | 沿用 T06d 范围 | `code_review_006`，`CHANGES_REQUIRED` | 未进入 | 只读复核，32 项摘要匹配。R15 的有界诊断、计数与分派排空已有对应静态路径。其余见下列三审记录。 |
| 006 / 三审后 AC-11 补充，基准 `e2f511f`，`spec.md 20D99D60FB12`、`plan.md FFC73ACFDDBF`、`tasks.md 5ECB149996DA` | `review_006`，`PASS` | 待 T06h 交付后复审 | 待 T07 | AC-11 责任上限、两项核实及三审反例通过独立方案复审。 |
| 006 / T06h 实施交审，基准 `e2f511f`，见下列三审后交审清单 | 沿用 T06g `PASS` | 待 T06 独立代码复审 | 待 T07 | 三审五项实施级检查完成，保留此前清单。 |
| 006 / 第四轮独立代码审查，隔离基准 `e2f511f`、`tasks.md B1152C509DDE` | 沿用 T06g `PASS` | `code_review_006`，`PASS` | 待 T07 | 32 项文件摘要匹配。主工作区同步版另行复核。 |
| 006 / 同步主工作区，2026-12-27，基准 `00570d5`，005 文档 `91392e5`，交审 `tasks.md C3BECF18DC78` | 沿用 T06g `PASS` | `code_review_006`，`PASS`，同步版及两处共享 CMake 通过复核 | `verify_006`，`CHANGES_REQUIRED`，32 项指纹匹配。两配置 IPC 各 19/20，全量各 46/47 | [T07 独立验收证据](#t07-独立验收证据)记录 A 失败输出、B5 断言缺项、C 关闭后的资源计数及复测命令。修订后重新审查和验证。 |
| 006 / 首次 T07 后修订，基准 `00570d5`，`spec.md 66B232CD7DBF`、`plan.md 0A812D62B6D8`、`tasks.md C3C1535ADDCA` | `review_006`，T07a `PASS` | 待 T07d 及按需复审 | 待 T07e 和 T07 复验 | 核对冷启动严格判据、资源归属、测试入口、失败输出和连接结果。首次失败原样保留。 |
| 006 / T07d 首次独立代码审查，主工作区基准 `00570d5`、`tasks.md DBBDC06FD11A` | 沿用 T07a `PASS` | `code_review_006_resource`，`CHANGES_REQUIRED` | 未进入 T07e | 35 项摘要一致。发现失败位置、错误码比较、重复关闭通知及继承分片四项问题。 |
| 006 / T07d 首审修订交审，主工作区基准 `00570d5`，见下列复审清单 | 沿用 T07a `PASS` | 待 T07d 独立复审 | 待 T07e | 修订范围为两个测试源和验收记录。 |
| 006 / T07d 二审及 T07e，2026-12-27，主工作区基准 `00570d5`、交审 `tasks.md 1897CDF1FEC4` | 沿用 T07a `PASS` | `code_review_006_resource` 二审 `PASS`，35 项摘要匹配，首审四项关闭 | `verify_006`，`CHANGES_REQUIRED` | 双配置的输出和所有权检查通过。两处进程总量仍超冷启动基线，已完成独立归因，见 [T07e](#t07e-独立归因验证)。 |
| 006 / T07f 实证后修订，主工作区基准 `00570d5`、取证后 `tasks.md AAD66479844A` | `review_006`，T07f1 `PASS` | T07f2 已实施，待 T07f3 | 待 T07f4 及 T07 | 仅修订资源测量。T07e 原失败保留。[完整交审版本](#t07f-定向修正及复验) |
| 006 / T07f3、T07f4 及最终 T07，2026-12-27，主工作区 `00570d5`、交审 `tasks.md 5DDE7D5F553D` | 沿用 T07f1 `PASS` | `code_review_006_resource`，T07f3 `PASS`，35 项摘要匹配 | `verify_006`，T07f4、T07 均 `PASS` | 两配置 IPC 各 20/20、全量各 47/47。两段增量与独立对照一致，12 轮 C 的两终点及逐类回收均通过。[最终验收](#t07f4-与最终-t07-独立验收) |
| 006 / 第二阶段扩展或修复，每项另记 | 待审 | 待实现 | 待验证 | 待第一阶段交付 |

### 首轮意见及本次处置

以下只记录修订内容，由独立复审人判定是否解决。

| 编号 | 首轮要求 | 修订位置及复核依据 |
| --- | --- | --- |
| 1 | 纠正前置步骤依赖后续测试的问题 | 本清单 T02–T05 按层交付，T06 后再由 T07 运行 A–C。T08–T10 只要求本项 T07 和上级第一阶段联调，不以第二阶段结果为前提。 |
| 2 | 握手能识别提前业务 | AC-02、方案第 3、4 节改用四帧和最终新值确认。B1、B3、B5、D1 核对双方边界和序号。 |
| 3 | 落实登记、实体与健康许可归属 | AC-04、方案第 3 节分角色持有绑定、作废和再核实。B6、D2 验证三条后台通道协作。 |
| 4 | 明确绑定中停止、迟到答复与清理查询 | AC-06、AC-07、方案第 4、5 节规定写出顺序、一次完成、时间预算及各分支。B5、D4 检查绑定与停收的先后。 |
| 5 | 满队列下的外部失效及回收 | AC-06、AC-07、方案第 1、5 节明确凭据、保留槽、消费和销毁条件。D3、D4 注入满载和竞态。 |
| 6 | 补充 Receiver 控制进度、计数与跨策略样本 | AC-03、AC-05、方案第 4 节使用五个进度槽。B2、B3、D2 对照独立字节、原按下版本和不合法字段。 |


### 首轮代码审查及跨规格核对

R1–R8 汇总首轮问题，R9 另含 009 接口核对结果。原有 T01–T05 记录只对应下列历史摘要。B7 使用正常提交、主动关闭与合法否定回复。跨线程故障、异常时序和期限边界第一阶段审保护实现，第二阶段按 D 验证，不提前勾选。

| 编号 | 问题及拟处置 | 核对 |
| --- | --- | --- |
| R1 | 首次登记确定未发出后无法换预留。增加原预留凭据、本轮一次终态及受限本地撤除。未核实责任仍归原代。 | AC-09、方案 3、B7、D2 |
| R2 | ServiceHealth 作废与绑定放行分开检查。共用协调对象裁决先后。 | AC-04、方案 3、B6、D2 |
| R3 | 外部失效与真实提交、最后排空竞争。同步写入和封锁，封闭并清点外部唤醒。 | AC-06、AC-07、方案 5、B4、D3 |
| R4 | 旧进度票据保留进程句柄。限定证据所有者、读者和完成条件。 | AC-07、方案 5、C、D4 |
| R5 | 普通回复入队即释放入站槽，可过期写入。保留到真实提交或失效。 | AC-03、方案 4、B1、D2 |
| R6 | 首次停止的 4 秒界限未锁定。将首答和后续查询分别冻结。 | AC-07、方案 5、B5、D4 |
| R7 | 生产库可注入测试名称和映像，正常测试观察及失败输出保护不足。隔离工厂定义并补足直接证据。 | AC-01 至 AC-08、方案 1、6、A、B1、B4、B5、C |
| R8 | 丢弃的帧计入受理。按每类帧最终受理点统计。 | AC-04、AC-08、方案 6、B5、D2 |
| R9 | 009 需取消候选与就绪后停止互斥，同时要求成功写后才记关联、合法否定有对应收发诊断。009 T02 仍须核实实际接口与顺序。 | AC-07、AC-08、方案 5、6、B5、B7、D2 |
| R10 | 005 发现重连时同号且两端各缺一轮记录仍可能误配。v2 为业务请求、答复携带同一次请求的独立临时编号，错误回显不确认，取号不可用时保持业务并报告无关联。 | AC-10、方案 1、4、6、B2、B5、B8、C、D1、D2 |

### v2 代码复审意见与拟处置

| 编号 | 问题及待复核的修订 | 核对 |
| --- | --- | --- |
| R11 | 恢复结果没有绑定原授权和在用控制，迟到成功可能覆盖清理。恢复写及生效前复核，核实清理须等待本代占位和写入排空。 | AC-04、AC-11、方案 3、D2 |
| R12 | 普通接口能指定协议结果，占位失败未完整回滚。收口协议写入口，登记和撤销成组提交。B7 需用原协调对象换实体或 Receiver 并完成 B6。 | AC-09、AC-11、方案 3、B7、B10、D2 |
| R13 | 控制就绪但尚未提交绑定时丢失许可可持续空等。006 负责自动停收，009 合并原请求。 | AC-04、AC-07、方案 3、5、B9、D2 |
| R14 | 异常断开仍报成功，双端关闭测试受调度影响。分开记录本端首次关闭原因和排空，分别固定两种先后。 | AC-07、AC-08、方案 6、B5、C、D4 |
| R15 | 64 条普通诊断满时可静默丢掉所有无编号通知。按顺序计数，分批逐次交付原事件。 | AC-08、AC-10、方案 6、B10、D2 |

### 第三轮代码审查退回项

| 原项 | 所见问题与本轮处理 | 复核位置 |
| --- | --- | --- |
| R11 · 方案补充 | 恢复结果不明后允许再授权，可覆盖唯一的未核实目标。保留原登记与本次目标，全部核实前禁止新授权及普通撤销解锁。 | AC-11、方案 3、D2 |
| R13 · 实现 | 候选等待被唤醒后仍可无限等接入或等到握手超时。接入前、候选唤醒后及握手推进时均复核许可。 | AC-04、AC-07、方案 5、D2 |
| R13 · 实现 | 无旧项却在停止受理失败时返回 `Busy`，自动路径可永久停在封锁状态。保证专留项或异常关闭。 | AC-07、方案 5、D4 |
| R14 · 实现 | 排空遗漏实际回收错误，最终就绪复核把已到期误归身份失败。区分预期取消、真实故障和握手到期。 | AC-02、AC-08、方案 6、D1、D4 |
| R12 · 测试 | 单等 Service 完成可能读到 Watchdog 上次撤销记录。保留同一协调对象重选后的完整 B6，按本次新增记录核对两端。 | AC-08、AC-09、AC-11、B7 |

### T02–T05 交审清单

隔离工作副本基于 `e2f511f`。下列路径相对仓库根目录，摘要为 SHA-256 前 12 位。本清单所在的 `tasks.md` 单独随交审版本识别。独立审查前合并共享 CMake 时，应重新核对、记录合入版本的摘要。

- **T02** 核对四个角色、五对通道端点、14 个用途和纯计数时效。core 新增值类型、凭据接口和时效计算，沿用原目标。
- **T03** 核对固定头偏移、控制字段及方向、心跳 192 字节和三个完整快照样本。B2、B3 的测试源以独立字节构造期望值。
- **T04** 核对 Windows 创建与连接标志、窄权限 DACL、身份检查和重叠回收。C 的测试源覆盖真实本机双向消息边界、取消和复用同名测试端点。客户端以具体权限切换消息读模式的结果由 T07 在 Windows 验证。
- **T05** 核对跨通道登记、四步握手、顺序、时效、停收、邮箱和回收的实现路径及 A–C 用例源。D 组故障注入与回归留待第二阶段。四个程序的启动、日志适配和真实进程联调由 T02c 完成。

实施者在 VS 2022 开发者 PowerShell 中对全部新增 C++ 实现和 IPC 测试源执行 `cl /nologo /Zs /std:c++17 /EHsc /utf-8 /W4`。分别附加 `/MDd /D_DEBUG` 和 `/MD /DNDEBUG`，包含客户端 `src` 和 004 验收构建使用的 GoogleTest 头文件。两次退出码均为 0，未报告警告。`git diff --check` 和增改文件行尾空白检查通过。语法检查未链接或运行测试。正式 Debug / Release 构建、CTest 发现及 A–C 实测均待 T06 通过后由 T07 执行。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `83F1BA105876` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `AA622D498CBA` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `D42F30CF51A6` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `ED32AE240EB4` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `99BB0C98AD50` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `AB1049C3FD08` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `6B3D5E7D4AEC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `1B04954D3E6B` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `EB92A39B9EAF` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `CEA9E19A3027` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `640EA9985FDC` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `C49EAEEA5F00` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `49274067389F` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `6A0798AFB832` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_internal.h` | `0D45E07FC9CE` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `B5D9D5AB35C8` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `6D4128C69674` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `52FAE873A1A2` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `630E930C312C` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `EDDB2A1F0A12` |
| `specs/006-local-ipc/plan.md` | `CB5099BDFE6F` |
| `specs/006-local-ipc/spec.md` | `DA97026AE316` |


### 方案联动前的实施交接

此记录保存隔离副本阶段状态，基准 `e2f511f`。R1–R7 及 R9 中与诊断策略无关的修订已写入代码和测试源，按原复审通过的接口核对。T06b、T06c 等联动后的诊断实现及最终交审复核完成后再勾选。

- R1、R2 与 R9 的停收分支。Service 的登记占位、终态和原预留撤除由协调对象串行处理。绑定写与登记作废共用协调对象裁决，已提交绑定和 `Bound(true)` 按现有原代与许可核验。就绪发布与候选取消共用会话状态锁。对照 009，第一个登记核实与提交完成后才开始读取同条 ServiceHealth 上的下一次撤销，过期或关闭先行时丢弃核实结果。
- R3、R4。快照的系统提交和本代封锁共用凭据临界区。外部唤醒封口后等待进入者退出，再排空通知。登记证据由 Watchdog 当前登记持有，交付票据用弱引用。Windows 测试保留旧票据到句柄计数检查之后。
- R5、R6。普通回复保留原入站槽及期限，实际提交前复核。首轮停止的四秒裁决、答复提交期限和后续新号查询各自保存。B4 增加经过实际发送和交付的时效用例，B7 增加未受理、未发、明确拒绝、候选取消及就绪未分派停收的用例。
- R7。生产入口只构造固定管道和映像策略，共用 Windows 适配在翻译单元内使用内部链接。隔离工厂和生产映像表的合成核对只进入 IPC 测试。B1 增加实际五类端点、握手和两个布尔答复的核对。
- R8 及 R9 中的请求关联、B5 的跨通道诊断证据等着 005、006 联动契约复审。目前暂留上一版设计下的阶段代码，009 所需快速回复诊断顺序还须根据新契约完成并复核。

本阶段对全部新增实现和 IPC 测试源分别使用 MSVC `/Zs /std:c++17 /EHsc /utf-8 /W4` 和 `/MDd /D_DEBUG`、`/MD /DNDEBUG` 检查，最终两次退出码均为 0。正式构建、Windows 管道及 CTest 待独立代码审查通过后验证。以下为阶段快照，最终交审时按新版本刷新。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `83F1BA105876` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `EC9DD3ACB1AC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `005B2E5E9888` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `CE45DA64EF6B` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `4D92D3BC8405` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `0863E6A94559` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `6B3D5E7D4AEC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `36714E920BE2` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `152538158A65` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `05495F598348` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `640EA9985FDC` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `C49EAEEA5F00` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `49274067389F` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `5E5349C3141A` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `E766C15327E1` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `15C612679A13` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `2586D3A165C7` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `EBDA3B3E122C` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `792FE9DF1747` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `6655FA442EE0` |
| `specs/006-local-ipc/plan.md` | `5D277C1DA13B` |
| `specs/006-local-ipc/spec.md` | `0F15465E4E13` |


### v2 最终实施交审清单

基准 `e2f511f`。保留上述首审和阶段快照。以下是本轮代码复审的文件摘要，`tasks.md` 摘要随交审回复单列。同步至主工作区时需逐条合入共享 CMake 并重算摘要。

| 范围 | 实施自查证据 |
| --- | --- |
| R1、R2、AC-09 | `ReceiverBindings` 持有首次预留身份和登记占位。唯一终态先锁定，完成槽返还后才允许本地撤除。绑定系统写、健康许可作废及成功回复放行均按同一协调对象裁决。控制握手已就绪后须有远端清理结果才准撤销。Watchdog 在同条 ServiceHealth 先结束登记核实、期限及状态裁决，再处理后续撤销。 |
| R3、R4 | `ControlLease` 串行裁决已验证快照的系统提交和封锁。外部唤醒先登记在用数，关闭封口、排空后再发最终通知。Watchdog 当前登记持有实例证据，进度只存弱引用。C 保留旧票据至会话仍存活的句柄检查之后。 |
| R5、R6 | 普通与自动回复按原槽及期限复核投递和实际写入。首次停止结果按四秒界限锁定，此后成功只影响新号查询。 |
| R7 | 生产库只调用固定工厂，底层策略以翻译单元内部链接复用。测试目标单独编译随机隔离工厂和角色映像核对。本端固定管道名称保留原命名约定。 |
| R8、R9 | 业务帧计数在实际写完成、自动请求受理、最终业务交付或 `Replied` 裁决后增加。候选取消与本端就绪共用状态锁。早到答复先独立结算，整帧写完成后按先请求后回复发送诊断。合法否定回显原编号并关联。 |
| R10、AC-10 | `MessageRule` 集中决定 40 或 56 字节头，发送上限含头，入站容量按实际整帧计费。业务请求取独立 16 字节编号，四次尝试和 85 项固定表由发起端管理。已提交编号在终态与写操作均回收后归还。错误回显只发无关联拒绝，并继续等待同一请求。全零逐字节回显，双方各有一次降级，业务仍完成。 |

A–C 测试源包含固定字节、四角色的五条通道、快照源时间、快速回复、合法否定、重连同号、零号查询、首次预留撤除和候选停收。C 两轮使用真实管道和生产随机编号，对照独立收发预期、双方关联顺序和句柄排空。失败输出的敏感字段比较使用布尔断言。第二阶段 D 的完整注入矩阵仍待后续执行。

对全部新增实现和 IPC 测试源执行 MSVC `/Zs /std:c++17 /EHsc /utf-8 /W4`，附加 `/MDd /D_DEBUG`、`/MD /DNDEBUG` 分别退出 0。行尾空白和 `git diff --check` 通过。未链接或运行测试。正式双配置构建、真实 Windows 消息模式和 A–C 结果由 T07 记录。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `83F1BA105876` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `452F77C0177D` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `A147C5F4A142` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `600878C3D6E3` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `039AEC066B6E` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `EA475CA6C0EC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `BB6B11C1A84B` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `05495F598348` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `EC49ED5B726E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `C4028E1099EA` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `E766C15327E1` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `6F3FD5BF7D01` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `24EE853EFDCE` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `B237DFDB17CB` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `792FE9DF1747` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `18E3B6D9DCD2` |
| `specs/006-local-ipc/plan.md` | `76AAE18F9B6B` |
| `specs/006-local-ipc/spec.md` | `6B82F3816E2F` |


### R11–R15 最新实施交审清单

基准 `e2f511f`。以上摘要保留其各自审查与交付时点。以下文件摘要为此次代码复审版本，`tasks.md` 摘要随交审回复单列。同步主工作区的共享 CMake 后须更新对应摘要。

| 范围 | 实施自查证据 |
| --- | --- |
| R11 | 独立恢复所有者提交当前原代视图。恢复占位保存原视图及版本、原控制弱凭据、目标连接和句柄。提交系统写与肯定答复的裁决都持协调对象和凭据锁。停收或关闭唤醒在途恢复，未写结算 `NotSent`，已写结算 `Unknown` 并保留可能的远端责任。完成回调归还和实际写回收分别计入，二者都归还后才能按最新暂停视图核实清理。 |
| R12 | 普通头文件公开专用提交、预留与只读查询、本地清理。协议结果只由会话实现裁决，恢复入口由内部恢复所有者使用。提交先暂存本地表项和发送预算，再原子提交协调占位。容量、队列或分配失败回滚本地暂存并保留先前状态。编译期访问检查和 B7 同对象更换实体或 Receiver 再跑 B6 的测试源已补齐。 |
| R13 | 许可作废在协调对象按控制连接锁存，禁止旧代绑定。已就绪而未绑定时自动受理同代保留停止，已放行的控制继续收输入。B9 覆盖就绪通知分派前、分派后和已经放行三种情况。 |
| R14 | 连接成功和最终断开各用独立位置，候选终止只有连接失败。本端先于回收锁存首因及实际错误码，回收错误能使原正常关闭失败。正常 B5/C 使用双端关闭门，在双方进入取消入口后才归还任一端传输，仍执行原系统取消。另有错回显拒绝的无关联样本及候选主动取消归因。 |
| R15 | 固定 64 个普通诊断槽，每槽一个前置数及另一个尾数。零号按原顺序逐次分派，`dispatchPending` 每轮最多 64 个回调。关闭先排空诊断再发 `onClosed`，未排空的再次等待仍可完成。B10 核对同连接正常、两次降级、恢复正常的四轮应答，以及两端最终顺序。 |

使用 MSVC `/Zs /std:c++17 /EHsc /utf-8 /W4` 对全部新增实现与 IPC 测试源做语法检查，`/MDd /D_DEBUG` 和 `/MD /DNDEBUG` 分别退出 0，最终无警告。增改文件无行尾空白，`git diff --check` 通过。T06 独立复审后才由 T07 执行正式构建和 A–C 验证。D2 的完整饱和与恢复故障矩阵、D4 的异常断开矩阵仍在第二阶段。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `83F1BA105876` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `2F8F9F1D5E78` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `E921E607C37D` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `82EF5211EB3C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `6CB345C21B42` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `49DF0EE7F996` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `9E226AB39A2F` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_recovery_internal.h` | `6A098BFE5D6A` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `2553DE6ECF51` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `506E1C14A07E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `A18DE477B5E8` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `E766C15327E1` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `6F3FD5BF7D01` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `24EE853EFDCE` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `D1E1558C266D` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `792FE9DF1747` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `18E3B6D9DCD2` |
| `specs/006-local-ipc/plan.md` | `6EB8DCF87493` |
| `specs/006-local-ipc/spec.md` | `5EA97D93106A` |


### T06h 三审后交审清单

基准 `e2f511f`。保留此前独立审查和实施快照，本表用于本次代码复审。`tasks.md` 摘要随交审回复单列，共享 CMake 同步后须重新计算摘要。

| 三审反例 | 实施者核对 |
| --- | --- |
| 1 · R13 候选等接入或握手期间许可作废 | 每次等待返回都复核同代作废标记。提交接入、握手读和握手写时，Service 固定先锁会话再锁协调对象，复核后才提交单个非阻塞操作。作废先行则不再提交。已有待决操作进入取消回收，未就绪端不发就绪、输入失效或停止帧。核对 D2 的接入前、接入待决、握手读写待决和就绪裁决。 |
| 2 · R11 恢复写后不明再重连 | 原 A 与不明目标 B 在同一终态裁决中保留。恢复授权及登记、撤销提交均拒绝第三连接，待核实责任不能由普通清理或上次回包清空。仅受信所有者以最新暂停视图确认 A、B 全部核实、控制已关且本地已清理，满足在途项排空后才能一次解除。核对 D2 中 B 尚未发出或明确被拒仍可重新授权，首次登记未绑定的普通撤销路径保留。 |
| 3 · R13 首次停止没有占位但发送队列拒收 | 已有停止项才合并为 `Busy`。无项而受理失败时封锁原代，以容量或协议原因关闭并返回无句柄的 `Closing`，不把清理标记为已确认。请求完成项使用固定 16 个普通位置加一个停止位置，封锁时结算绑定不再分配队列。核对 D4 同代失败、关闭和原清理责任保留。 |
| 4 · R14 最终握手到期与取消回收失败 | 最终就绪前分开裁决期限与身份，握手到期记录 `Timeout`。Windows 排空收集 `GetOverlappedResult` 的返回值及首个实际错误。预期取消和已退役读写的终态不冒充回收错误，若仍不能确认操作终结则继续持有缓冲和句柄，等待到时仍为 `Timeout`。已确认回收后，实际回收错误使原正常断开报告失败。已有关闭首因保留。核对 D1 到期及 D4 正常完成、预期取消和错误三路。 |
| 5 · R12 B7 拒绝诊断读到上一轮 | 排空上一轮并记录两端独立基线。保持 Watchdog 回包写完成未报告，让 Service 先接收本次否定，再放行并等两端恰好新增各两条。仅比较本次四条完整关联及同次线上登记、否定回复，继续用原协调对象换预留完成 B6。 |

对全部 IPC 实现和测试源执行 MSVC `/Zs /std:c++17 /EHsc /utf-8 /W4`，`/MDd /D_DEBUG` 与 `/MD /DNDEBUG` 两次退出 0，无警告。`git diff --check` 及增改文件行尾空白检查通过。以上记录是语法和静态复核。正式构建、A–C 和 Windows 实测由 T07 在 T06 通过后执行，D1、D2、D4 完整故障测试按第二阶段安排。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `83F1BA105876` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `2F8F9F1D5E78` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `01DF5EAAC4FD` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `EA86897474BC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `23C352AE12A4` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `69A6AF2C9835` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `CE9B9CC5A936` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_recovery_internal.h` | `6A098BFE5D6A` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `2553DE6ECF51` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `506E1C14A07E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `4C0B6DAF4495` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `E766C15327E1` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `6F3FD5BF7D01` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `24EE853EFDCE` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `CD9DE2BB5801` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `792FE9DF1747` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `18E3B6D9DCD2` |
| `specs/006-local-ipc/plan.md` | `FFC73ACFDDBF` |
| `specs/006-local-ipc/spec.md` | `20D99D60FB12` |


### 主工作区同步交审清单

主工作区基准为 `00570d5`，005 文档基准为 `91392e5`。隔离副本基准为 `e2f511f`，保留第四轮已审的 32 项文件与任务记录。

两处共享 CMake 保留 005 已验内容。客户端源目标只在 `motedeck_core` 加入三份输入值和时效文件，测试只向既有 `motedeck_core_tests` 加入 IPC 用例和测试工厂所需系统库。独立 IPC 目标清单及其余实现、测试和规范逐项与已审隔离摘要比对一致。

下列 SHA-256 前 12 位用于审查主工作区同步版本，`tasks.md` 的自摘要随交审回复单列。版本同步后只做静态范围和摘要检查。由 `code_review_006` 复核同步内容及共享 CMake，随后由 T07 执行 Debug、Release 和 A–C 验证。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `D9145784824B` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `2F8F9F1D5E78` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `01DF5EAAC4FD` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `EA86897474BC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `23C352AE12A4` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `69A6AF2C9835` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `CE9B9CC5A936` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_recovery_internal.h` | `6A098BFE5D6A` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `2553DE6ECF51` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `506E1C14A07E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `4C0B6DAF4495` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `17EC447FF85D` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `6F3FD5BF7D01` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `24EE853EFDCE` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `CD9DE2BB5801` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `792FE9DF1747` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `18E3B6D9DCD2` |
| `specs/006-local-ipc/plan.md` | `FFC73ACFDDBF` |
| `specs/006-local-ipc/spec.md` | `20D99D60FB12` |

### T07 独立验收证据

2026-12-27，`verify_006` 在主工作区 `feature/client-architecture` 验证 `00570d5` 和交审清单 `C3BECF18DC78`。32 项 SHA-256 前 12 位均匹配。使用普通权限 Windows x64、VS 2022 v143、MSVC 19.44.35214.0、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64、CMake / CTest 3.24.2。本地 `packages/googletest-v1.14.0.tar.gz` 的 SHA-256 为 `8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7`。

独立构建目录 `$build` 为 `.build/t02b-independent-verify-46b765ea`，日志留在该目录的 `acceptance/`。会话设置 `QT5_ROOT`、Qt `bin` 和平台插件目录，`MOTEDECK_GTEST_ARCHIVE` 解析为上述本地归档。执行 A 的双配置命令及以下补充命令。

```powershell
cmake -B $build -S . -G 'Visual Studio 17 2022' -A x64 -T v143 "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT" -DBUILD_TESTING=ON "-DMOTEDECK_GTEST_ARCHIVE=$env:MOTEDECK_GTEST_ARCHIVE"
$filter = '^core\.(PipeValidation|PipeCodec|PipeSession|PipeLifetime|InputFreshness|VoiceDeferred)\.'
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    ctest --test-dir $build -C $mode -N -R $filter
    ctest --test-dir $build -C $mode -R $filter --output-on-failure --no-tests=error
    ctest --test-dir $build -C $mode -N
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    foreach ($attempt in 1..3) {
        ctest --test-dir $build -C $mode -R '^core\.PipeValidation\.LocalWindowsPairs$' --output-on-failure --no-tests=error
    }
    ctest --test-dir $build -C $mode -R $filter -V --output-on-failure --no-tests=error
    dumpbin /linkermember:2 "$build/lib/$mode/motedeck_ipc.lib"
    dumpbin /symbols "$build/lib/$mode/motedeck_ipc.lib"
}
```

#### A · 构建、发现和回归

配置和两次构建退出码均为 0，Qt 三个模块的双配置链接探针通过。两配置均发现 IPC 20 项、全量 47 项，无缺项、跳过或超时。IPC 各通过 19/20，全量各通过 46/47，失败均为 C 的 `PipeValidation.LocalWindowsPairs`，两种运行的 CTest 退出码均为 8。全量各配置的 core、buttons、ui、diagnostics 分别为 22/23、1/1、1/1、22/22。日志为 `configure.log`、`*-build.log`、`*-ipc-discovery.log`、`*-full-discovery.log`、`*-ipc.log`、`*-full.log`。

两配置四个入口、七份静态库、四个测试程序均非空，Release 有四份同名非空 PDB。Release 链接采用 `/DEBUG:FULL`，四入口均有与 004 相同的 Qt `qtmain.pdb` 缺失警告 `LNK4099`。实际编译和链接行及 `dumpbin /linkermember:2`、`/symbols` 显示，生产库外部可调用工厂仅 `makeWindowsIpc`，接收调用方自选管道和映像的 `makePipe` 为内部符号。随机管道名及测试映像工厂仅编入 `motedeck_core_tests`。证据见 `*-artifacts.log`、`*-ipc-linkermember.log`、`*-ipc-symbols.log`、`*-build.log`。

用 004 独立验收树 `.build/t01-8ee17b3f31864c47bd47f2f2ecf8a6c8` 同环境 Release 文件同名对照，大小单位为字节。四入口的 `dumpbin /dependents` 导入集合无变化。`motedeck_core_tests.exe` 新增 Windows 自带 `ADVAPI32.dll` 和 `BCRYPT.dll`，分别用于令牌及安全描述符校验、系统随机源。IPC 库还引用 Kernel32 的管道、进程和取消 I/O API。四入口与 IPC 实际接线随 002 T02c 验证。证据见 `Release-size-delta.log`、`Release-import-delta.log` 和 `*-deps.log`。

| Release 文件 | 本轮 | 004 基线 | 差值 |
| --- | ---: | ---: | ---: |
| `motedeck_ipc.lib` | 2,372,626 | 18,230 | +2,354,396 |
| `MoteDeckWidget.exe` | 20,480 | 20,480 | 0 |
| `MoteDeckService.exe` | 14,848 | 14,848 | 0 |
| `MoteDeckReceiver.exe` | 14,336 | 14,336 | 0 |
| `MoteDeckWatchdog.exe` | 14,336 | 14,336 | 0 |

**A 未通过。** 全量回归的 C 失败见下文。B5/C 的诊断在内存内检查合成实体，`*-ipc-verbose.log` 另外扫描合成实体、测试管道前缀和编解码样本，两个配置均为零命中。`IPC-output-scan.log` 同时记录每配置 20 条 GoogleTest 启动横幅和 4 条失败断言打印了绝对源码路径。失败输出保护还缺少布尔比较，`tests/ipc/pipe_session_tests.cpp:913` 直接比较数组迭代器，`:927` 对潜在非空的语音规则指针使用 `EXPECT_EQ`，`:578`、`:644`、`:1340` 等直接展开请求句柄编号。`tests/ipc/pipe_codec_tests.cpp:98`、`:229` 等直接展开帧序号。静态核对 GoogleTest 1.14 的比较失败格式化路径会打印操作数。未改动代码或注入错误来制造输出。

#### B · 合成角色正常路径

下表用例均由 A 的 IPC 正则发现和运行，`Debug-ipc.log`、`Release-ipc.log` 逐项记录结果。19 个用例两配置均通过，B5 的断言缺项单独标记。

| 组 | 已执行用例 | Debug / Release 结果和计数 |
| --- | --- | --- |
| B1 | `PipeValidation.AllowedPairs`、`VoiceDeferred.FiveChannels` | 各 2/2。五对角色均使用四步握手，核对两类查询的布尔答复和一次完成。五种通道及 ReceiverHealth 重连均被观察，无第六种通道。 |
| B2 | `PipeCodec.HeaderAndControls`、`PipeCodec.Progress` | 各 2/2。两类空查询各 58 字节，两类进度各 232 字节，覆盖头部、扩展、固定字节样本及原编号回解。 |
| B3 | `PipeSession.BindAndDeliver`、`PipeCodec.CompleteSnapshot` | 各 2/2。绑定后每轮各交付单键、双键和全松开一次，快照对应 72、84、60 字节。 |
| B4 | `InputFreshness.SourceTicks` | 各 1/1。一次快照经发布、接收及模拟消费保留源计数，收发时钟及消费检查通过，持续按住时失效次数为零。 |
| B5 | `PipeLifetime.OrderlyStop`、`PipeValidation.SafeDiagnostics`、`PipeValidation.UnassociatedProtocolRejection` | 各 3/3。逐端停收失效和最终通知各一次，关联交换两端共四条，早到回复保序。测试证据仍缺一项，`tests/ipc/pipe_session_tests.cpp:658–684` 检查开头为 `Connect` 且恰好一次，但未断言 `Connect` 的 `Succeeded`。该共享检查也用于 C。 |
| B6 | `PipeSession.RegistrationLifecycle` | 各 1/1。两个预留轮次验登记、两类进度、健康端重连及同代停收撤销。控制端在重连时失效次数为零。 |
| B7 | `PipeSession.ReleaseUnregistered`、`PipeSession.ReleaseBeforeRegistrationWrite`、`PipeLifetime.CancelOpening`、`PipeLifetime.StopBeforeReadyDispatch` | 各 4/4。未受理零完成，已受理按分支各完成一次，本地撤除前排空，旧凭据无效，候选停止覆盖握手中及就绪未分派。 |
| B8 | `PipeValidation.TraceAcrossReconnect` | 各 1/1。两轮同请求号、不同诊断编号。每轮线上请求和答复及两端四条诊断核对一致。 |
| B9 | `PipeLifetime.StopUnboundOnPermitLoss` | 各 1/1。两个未绑定场景各自动停收一次，序号 3。已放行后关闭健康端，新增快照仍交付，失效次数为零。 |
| B10 | `PipeValidation.UnavailableTraceOnQuery`、`PipeValidation.DiagnosticSequence` | 各 2/2。四次查询各完成一次，两次无号查询每端各一次降级。两套构建均通过登记结算、远端清理及恢复入口的编译期访问检查。 |

#### C · Windows 本地管道

**C 未通过。** 用 `core.PipeValidation.LocalWindowsPairs` 在普通权限测试进程内运行真实 Win32 命名管道，角色映像由隔离测试工厂提供。两配置均核对五对端点，逐方向比较两条原始消息及边界，执行两轮登记绑定、快照、进度、停止、撤销和双端关闭。同名测试端点再创建和旧许可作废的断言未失败。`tests/ipc/windows_pipe_tests.cpp:119–120` 在 `waitClosed` 后测得 74 个句柄、5 个线程，`:126–127` 在场景销毁后测得 76 个句柄、5 个线程，起点为 69 个句柄、4 个线程。两配置的常规 IPC、全量及三次单用例复跑和详细输出复跑的失败相同，未确认差额的资源归属。执行 A 下的单用例命令可复现，证据见 `*-C-repeat-*.log`、`*-ipc.log` 和 `*-ipc-verbose.log`。B5 所列连接成功诊断断言缺项同样影响 C 的证据。

**结论。** `CHANGES_REQUIRED`。T07 与 002 T02b 保持待完成。先复核失败输出和资源计数，经独立代码复审后重跑 A–C。第二阶段 D、四个真实入口的跨进程权限、日志接线、真实遥控器、桌面输入及语音均随原任务验证。

### 首次 T07 后的补证及复验记录

| 待补证据 | 要求 | 状态 |
| --- | --- | --- |
| 原版本分段归因 | 首次计数对应的分段读数、资源类别、独立对照和证据边界 | 已补证。首次差额由系统随机源和 GoogleTest 原失败报告路径逐项解释，见 [T07e](#t07e-独立归因验证)。 |
| 首轮受审版 C | 双配置空白对照、逐类取得与释放、两处终点、独立和同进程复跑 | `CHANGES_REQUIRED`。各类别均归还，两个终点的冷启动总量检查仍失败。 |
| 实际修正及复审 | 持有者、修正位置、前后证据、最终版本及独立审查结果 | [T07f](#t07f-定向修正及复验) 方案、代码及 [T07f4](#t07f4-与最终-t07-独立验收) 定向复验均 `PASS`。 |
| A、B5、C 及全量 | 双配置发现与构建、输出检查、连接结果、资源归还和全部原用例 | [最终 T07](#t07f4-与最终-t07-独立验收) `PASS`。 |


### T07b、T07c 实施交审清单

主工作区基准为 `00570d5`，沿用已验 005 及原 006 同步清单。T07a 通过的规格和方案原样保留。下列为本轮交审的全部 35 项 SHA-256 前 12 位，`tasks.md` 自摘要随交审回复单列。

- T07b 只更改核心测试目标的入口和测试源，沿用 `GTest::gtest`、既有核心用例、原生发现、`core.` 前缀、超时及其他测试组。测试私有入口替换默认结果监听器，保留 CTest 跳过标记及原失败退出码。故意失败用例仅以唯一参数注册并运行，四个位置依次为指针、迭代器、原始编号和标记内容，前三项非致命，末项致命。检查的标记为合成值 `motedeck-ipc-output-probe-private-marker`，输出不含这些原值。
- B5、C 的正常端点共用 `verifyEndpointDiagnostics`，每端首条且唯一的 `Connect` 必须为 `Succeeded / None` 且无错误码和关联。核对最终一次成功断开、`onClosed` 保存的诊断总数及随后零条诊断。五通道两轮及两轮各自的 ReceiverHealth 重连沿用同一检查。
- T07c 的 `LocalWindowsPairs` 记录 13 个固定样点，涵盖冷启动、命名、五对原始传输各自销毁、两轮的全通道活跃和健康重连、全部 `waitClosed` 完成以及场景销毁。最后两处采样完成后才打印并断言，继续同时核对本轮和同进程首次冷启动的句柄总量及线程总量。两处都保留旧许可，首处会话仍在。独立计数模式用同一采样器连续取三次，只检查采样的自有开销。
- 真实 Windows 适配内部记录每次成功取得和实际关闭结果，按唯一取得槽转移句柄所有权。启用宏只在 `tests/ipc/windows_pipe_factory.cpp` 包含私有实现头时生效，保留 Win32 参数、释放调用及 `GetLastError`。预期覆盖五对裸传输及其重开、九对场景传输、18 个真实会话工作线程。线程监测只复制同步权限的不可继承句柄，等会话自身完成后做零等待并关闭。快照和线程监测各计成功释放、失败、在用及重复，不充当 IPC 自有资源。无净额扣减或逐轮移动基线。
- 两配置已用 MSVC `/Zs /W4 /std:c++17 /EHsc /utf-8` 对核心测试、IPC 测试和生产 Windows 入口源做语法检查，附加 `/MDd /D_DEBUG` 和 `/MD /DNDEBUG` 均退出 0。已静态核对独立入口、CTest 跳过模式和受限断言，并通过 `git diff --check`。未执行构建、链接或运行测试。当前观测版本尚无新运行计数，T07d、T07e、按证据处置的 T07f 及最终 T07 均待独立执行。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `D9145784824B` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `2F8F9F1D5E78` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `01DF5EAAC4FD` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `EA86897474BC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `23C352AE12A4` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `69A6AF2C9835` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `CE9B9CC5A936` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_recovery_internal.h` | `6A098BFE5D6A` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `2553DE6ECF51` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `506E1C14A07E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `974F6FE9FC16` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `11B13960BD69` |
| `apps/windows/motedeck-cpp/tests/ipc/ipc_test_main.cpp` | `4E919124A0F0` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `2E37DE688C3D` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `DCF84BDCD124` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `366AC0ECEA43` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `10A2C6770A0B` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `7570B81CA0AE` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_resource_observation.cpp` | `34E4659818AB` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_resource_observation.h` | `CDE82378FFBB` |
| `specs/006-local-ipc/plan.md` | `0A812D62B6D8` |
| `specs/006-local-ipc/spec.md` | `66B232CD7DBF` |


### T07d 首审修订交审清单

以主工作区 `00570d5` 为基准。相对首审的 35 项清单，本次只更新 `ipc_test_main.cpp`、`pipe_session_tests.cpp` 及本记录。保留已审 T07a 规格、资源观测和两处严格总量检查。

| 首审问题 | 实施修订与静态核对 |
| --- | --- |
| 专用输出检查没有实际位置标识，标记比较不充分 | 四个检查位置在各自的断言作用域内固定为 1、2、3、4，失败出现次序不决定编号。末项比较两个等长而内容不同的合成字符串，末字节分别为 `r`、`x`。监听器仅报告受控位置和致命性，普通断言只给行号数字，无文件路径或原文。 |
| 比较断言展开原始系统错误码 | 三处先在内存中比较系统错误码，再将具名布尔结果传给 GoogleTest。 |
| 收尾重新分派可能补出第二次关闭通知 | `Probe::onClosed` 第一次保存诊断数，第二次起立即报告失败，即便发生在 `closeAll` 的后续分派。C 仍在两处样本均已采集后才检查资源总量。 |
| 继承分片可以跳过专用单用例 | 只在两个专用入口启动时移除其进程内的三个 GoogleTest 分片变量，避免跳过唯一用例或创建分片状态文件。正常执行沿用原生分片。专用入口额外核对恰好一项待跑且无跳过，未执行不报成功。 |

两个修改的测试源通过 MSVC `/Zs /W4 /std:c++17 /EHsc /utf-8` 的 `/MDd /D_DEBUG` 和 `/MD /DNDEBUG` 语法检查，均退出 0，无警告。`git diff --check` 通过。未链接或运行，正式的继承分片、专用入口输出与资源结果留给独立阶段。

下列为复审版本全部 35 项的 SHA-256 前 12 位，`tasks.md` 自摘要随交审回复单列。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `D9145784824B` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `2F8F9F1D5E78` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `01DF5EAAC4FD` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `EA86897474BC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `23C352AE12A4` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `69A6AF2C9835` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `CE9B9CC5A936` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_recovery_internal.h` | `6A098BFE5D6A` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `2553DE6ECF51` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `506E1C14A07E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `974F6FE9FC16` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `11B13960BD69` |
| `apps/windows/motedeck-cpp/tests/ipc/ipc_test_main.cpp` | `D52631BD0484` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `2E37DE688C3D` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `DCF84BDCD124` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `3DB95F3EA546` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `10A2C6770A0B` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `7570B81CA0AE` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_resource_observation.cpp` | `34E4659818AB` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_resource_observation.h` | `CDE82378FFBB` |
| `specs/006-local-ipc/plan.md` | `0A812D62B6D8` |
| `specs/006-local-ipc/spec.md` | `66B232CD7DBF` |

### T07e 独立归因验证

2026-12-27，`verify_006` 在普通权限 Windows x64 上核对 `00570d5` 和 `tasks.md 1897CDF1FEC4`，受审清单 35/35 匹配。使用 MSVC 19.44.35214.0、VS 2022 v143、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64、CMake / CTest 3.24.2 及原固定 GoogleTest 归档。沿用首次 T07 的配置与双配置构建命令，新目录为 `.build/t02b-t07e-independent-9d23ce73`，配置及两次构建均退出 0。以下日志均相对此目录的 `acceptance/`，原构建和原证据另存。

```powershell
foreach ($mode in 'Debug', 'Release') {
    $test = "$build/tests/$mode/motedeck_core_tests.exe"
    & $test --gtest_list_tests
    & $test --motedeck-ipc-count-control
    & $test --motedeck-ipc-output-probe
    ctest --test-dir $build -C $mode -N
    foreach ($attempt in 1..3) {
        ctest --test-dir $build -C $mode -R '^core\.PipeValidation\.LocalWindowsPairs$' -V --output-on-failure --no-tests=error
    }
    & $test --gtest_filter=PipeValidation.LocalWindowsPairs --gtest_repeat=3
    ctest --test-dir $build -C $mode -R '^core\.(PipeValidation|PipeCodec|PipeSession|PipeLifetime|InputFreshness|VoiceDeferred)\.' -V --output-on-failure --no-tests=error
    ctest --test-dir $build -C $mode -R '^core\.(PipeLifetime\.OrderlyStop|PipeValidation\.(SafeDiagnostics|UnassociatedProtocolRejection))$' --output-on-failure --no-tests=error
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
}
```

**原二进制与独立对照。** 首次 CTest 的 69 句柄 / 4 线程为原冷起点，原首断言前取到 74 个句柄，场景销毁后报告 76 / 5。原二进制 `--gtest_filter=PipeValidation.LocalWindowsPairs --gtest_also_run_disabled_tests` 的独立复现两配置均退出 1，受不同重定向环境影响绝对计数为 57 / 4、62 句柄、64 / 5，增量及四处失败一致。原 Debug 的硬件断点在首断言之前直接取到 4 条线程。分段摘要和原记录在 `.build/t02b-independent-verify-46b765ea/acceptance/resource-observation/attribution-summary.txt` 同目录。

- 原 Debug 的 `BCryptGenRandom` 入口和返回两次均显示首次主线程调用增加 4 个句柄，已识别一个 File、一个 Key，另两项句柄子类型未识别。四项均落在该 API 调用区间。单对真实传输建链新增 8 个 Event、2 个 File 和 2 个 Process，排空和析构后逐类归还。五对后恢复到随机源初始化后的总量。集成场景 18 个会话线程均在首断言之前退出，唯余一个新增 `WaitCompletionPacket`。创建栈从握手 `SystemIds::next` 的 `BCryptGenRandom` 经 Windows 注册等待进入线程池。正式验证另编译独立的无 IPC 对照，Debug、Release 各三次均重现首次主线程 +4、工作线程随机调用 +1、线程退出后总量仍 +5。见 `standalone-controls/*-rng-results.log`。
- 原程序首次断言失败时新增一个线程和一个 Thread 句柄，原 Debug PDB 将线程入口解析为 GoogleTest `ThreadLocalRegistryImpl::WatcherThreadFunc`。原两配置在无调试器下均观测到 Windows 调试输出互斥体由 0 变 1。用相同 GoogleTest 归档和默认监听器单独运行一个无 IPC 的合成失败，每配置三次均退出 1，失败前后为 +2 句柄和 +1 线程，调试输出互斥体由 0 变 1。新版受限失败探针的 Debug 分段读数各两次为 70 / 4 至 71 / 5，新增线程符号仍为 watcher，调试输出互斥体保持为零。见 `standalone-controls/*-default-output-results.log` 和 `Debug-restricted-failure-observation.log`。原记录的 +5 / +7 句柄及 +1 线程与这些来源一致。硬件断点观察只覆盖 Debug，Release 的前后对照为原生运行。

**新版输出与空白。** 原生发现两配置各有 23 项 core。CTest 各发现 47 项，其中 20 项 IPC，逐名与原清单一致，两个独立项均未混入。分别在干净环境及 `GTEST_TOTAL_SHARDS=2`、`GTEST_SHARD_INDEX=1` 和隔离状态文件路径下单独运行两个入口。每配置的空白两次均退出 0，三样点均为 57 句柄 / 4 线程，快照取得和归还各为 1、2、3 次，其他资源及线程新增均为零。故意失败两次均退出 1，依次输出位置 1–4，前三项非致命，最后一项致命。每次一个失败、零跳过，未创建分片状态文件。直接运行全部 20 项 IPC 的子进程输出 189 行，CTest 详细运行的子进程输出 208 行。每配置分别核对两条输出流和合成标记，未识别行及禁出命中均为 0。另有 60 行 CTest 工具元数据，按三种固定标签单独计数。证据见 `*-T07e-command-status.log`、`*-count-control-*.log` 及 `*-output-probe-*.log`。

两配置测试入口对象各有一个 `main`，实际核心测试链接包含 `gtest.lib`、测试工厂和观测对象，生产 IPC 库无自选管道、测试映像、观测器或测试入口的外部符号。Release 四入口和原 006 相同，为 20,480、14,848、14,336、14,336 字节，导入集合无变化。`motedeck_ipc.lib` 为 2,372,598 字节，比原 006 少 28，比 004 多 2,354,368。核心测试为 777,216 字节，比原 006 多 22,528，导入集合无变化。见 `T07e-symbol-isolation.log`、`Release-size-and-import-comparison.log`、两配置构建及符号日志。B5 定向各 3/3，包含连接成功和最终关闭只通知一次。两配置 IPC 各 19/20、全量各 46/47，唯一失败为 `LocalWindowsPairs`，两条 CTest 运行均退出 8。

**新版 C 冷起点及两处终点。** 两配置每配置三个独立 CTest 进程均退出 8，同进程三轮的测试程序均退出 1。两配置的 12 轮各取得 13 个有效采样点、130 条逐类记录。表中为句柄 / 线程，原始传输每对销毁均回到所在轮的命名后读数。详细的五通道活跃与重连样点见 `*-T07e-resource-summary.log`，独立及连续轮对应 `*-cold-C-*.log` 和 `*-same-process-C-three.log`。

| 运行方式，两配置一致 | 本轮起点 | 命名后及各原始对销毁后 | 两处终点，各自 | 相对本进程首次起点 |
| --- | ---: | ---: | ---: | ---: |
| 独立 CTest 进程，各三轮 | 59 / 4 | 63 / 4 | 64 / 4 | +5 / 0 |
| 同进程轮 1 | 57 / 4 | 61 / 4 | 62 / 4 | +5 / 0 |
| 同进程轮 2 和 3，各轮 | 63 / 5 | 63 / 5 | 63 / 5 | +6 / +1 |

两个终点均保留四个失效的旧许可，首处会话仍在。每一类成功取得数与成功关数相等，关闭失败、在用、重复关闭及观察失败均为零。每终点各类计数为管道 33、唤醒与连接、读、写事件各 28、进程证据 30、令牌 58、映像文件 60、线程监测 18。线程快照在 `WaitClosed` 为 12，在 `ScenarioDestroyed` 为 13。会话线程为 18/18 已退出。原始传输各对析构后在用为零。复核结果见 `T07e-ownership-cross-check.log`，两终点间本轮无新增失败输出。首轮的 5 个额外进程句柄来自随机源，首轮总量断言触发的 GoogleTest watcher 在后续两轮带来相对首次起点的第 6 个句柄和第 1 个线程。当前 `tests/ipc/windows_pipe_tests.cpp:190–191` 的严格检查仍失败，各类实测归还证据齐全。最小复现为上文单独 C 的命令。

**T07e 结论。** `CHANGES_REQUIRED`。进程级来源已归因，当前两个终点仍无法达到原冷启动总量判据。T07f 另行审查后处置。未改测量起点、等式或实现。本次检查为取证，最终受审版本仍需重跑完整 T07。T02b、T02c、第二阶段及实机验收保持待完成。

### T07f 定向修正及复验

最小复现为上节原受审版在新进程单跑 C。原 `windows_pipe_tests.cpp` 使用首次系统随机源调用前的计数核对两个终点。无 IPC 对照、受审版逐类计数和首断言前后观测已经解释差额。本次只调整测试时点的区分和对照核查。原 IPC 取得、归还与终点证据按上节保留。

| 验证范围 | 待登记证据 | 状态 |
| --- | --- | --- |
| T07f1 | 主工作区 `00570d5`，`spec.md 4B35748D88E7`、`plan.md E097226E5FF6`、`tasks.md 0D2EE39174D7` | `review_006`，`PASS` |
| T07f2 | 两份测试源、实施自查及下面 35 项摘要 | 已实施 |
| T07f3 | 35 项摘要，`ipc_test_main.cpp 59A72806FB5D`、`windows_pipe_tests.cpp 977FAAD34F72`、交审 `tasks.md 5DDE7D5F553D` | `code_review_006_resource`，`PASS` |
| T07f4 复验 T07e | 空白、失败输出、随机源独立对照、双配置 12 轮 C 的冷读数、逐段增量、两终点与各类回收 | `verify_006`，[`PASS`](#t07f4-与最终-t07-独立验收) |
| 最终 T07 | 同版 A–C 全量、双配置发现和退出码、无缺项、跳过或超时 | `verify_006`，[`PASS`](#t07f4-与最终-t07-独立验收) |

**T07f2 实施。** 真实管道用例在命名、身份核验、工厂建链和通信前按序采集冷读数、主线程直接随机调用后读数、辅助线程完成调用并 `join` 后读数。两个新增点仅有本次采样所需的线程快照。首轮固定值在进入被测操作前保存，后续轮次沿用。冷读数、分段变化与两个终点原值可由同一时间线核对。两处终点分别核对固定总量、本轮就绪总量和相对首次冷读数的实测增长。原始五对传输、两轮通信、四个退役视图及 18 条工作线程的检查均保留。时间线为 15 点，两终点的快照累计分别为 14、15。

独立参数 `--motedeck-ipc-rng-control` 注册并运行 `IpcRngControl.ProcessInitialization`，沿用专用入口的分片隔离、真实退出码和受限监听器。五点对照只做随机源调用和进程计数，验证两次重复调用各为零增长。合成检查覆盖完全相等、单终点多句柄、多线程、少句柄、无效读数、下一轮起点偏移，以及总增量相同但两段增量分配不同。正式跨进程核对使用同机两配置的实际样本。

两份测试源已通过 MSVC `/Zs /W4 /std:c++17 /EHsc /utf-8` 的 `/MDd /D_DEBUG` 和 `/MD /DNDEBUG` 语法检查，两次均退出 0，无警告。正式构建、运行、跨进程数据核对和验收结论由 T07f3 及 T07f4 后续登记。

主工作区基准 `00570d5`。相对 T07d 二审清单，只有上表已复审的两份方案文档和本轮两份测试源更新。下列为 T07f3 的 35 项 SHA-256 前 12 位，`tasks.md` 自摘要随交审回复单列。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `D9145784824B` |
| `apps/windows/motedeck-cpp/src/core/input_snapshot.h` | `2E90C3288387` |
| `apps/windows/motedeck-cpp/src/core/input_time.cpp` | `CBF4566B9251` |
| `apps/windows/motedeck-cpp/src/core/input_time.h` | `BEE7CBBFD99C` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_messages.cpp` | `2F8F9F1D5E78` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.cpp` | `01DF5EAAC4FD` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_session.h` | `2C2037219576` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_state.h` | `EA86897474BC` |
| `apps/windows/motedeck-cpp/src/ipc/channel/channel_worker.cpp` | `23C352AE12A4` |
| `apps/windows/motedeck-cpp/src/ipc/channel/connection_ids.h` | `4FEB50E6F4D9` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.cpp` | `69A6AF2C9835` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_bindings.h` | `CE9B9CC5A936` |
| `apps/windows/motedeck-cpp/src/ipc/channel/receiver_recovery_internal.h` | `6A098BFE5D6A` |
| `apps/windows/motedeck-cpp/src/ipc/CMakeLists.txt` | `2553DE6ECF51` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.cpp` | `820F2F3849C9` |
| `apps/windows/motedeck-cpp/src/ipc/codec/codec.h` | `CB0F587816D2` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.cpp` | `F47A080FDADE` |
| `apps/windows/motedeck-cpp/src/ipc/protocol/messages.h` | `D07D52B6972B` |
| `apps/windows/motedeck-cpp/src/ipc/transport/local_transport.h` | `506E1C14A07E` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.cpp` | `65ACF389E84D` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_ipc.h` | `72FC594E4EBE` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_impl.h` | `974F6FE9FC16` |
| `apps/windows/motedeck-cpp/src/platform/windows/ipc/windows_pipe_policy.h` | `B069223A047B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `11B13960BD69` |
| `apps/windows/motedeck-cpp/tests/ipc/ipc_test_main.cpp` | `59A72806FB5D` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_codec_tests.cpp` | `2E37DE688C3D` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_fixtures.h` | `DCF84BDCD124` |
| `apps/windows/motedeck-cpp/tests/ipc/pipe_session_tests.cpp` | `3DB95F3EA546` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.cpp` | `10A2C6770A0B` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_factory.h` | `356E933F0A26` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp` | `977FAAD34F72` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_resource_observation.cpp` | `34E4659818AB` |
| `apps/windows/motedeck-cpp/tests/ipc/windows_resource_observation.h` | `CDE82378FFBB` |
| `specs/006-local-ipc/plan.md` | `E097226E5FF6` |
| `specs/006-local-ipc/spec.md` | `4B35748D88E7` |

### T07f4 与最终 T07 独立验收

2026-12-27，`verify_006` 复核 `00570d5`、T07f3 交审 `tasks.md 5DDE7D5F553D` 及 35 项文件摘要。使用普通权限 Windows x64、VS 2022 v143、MSVC 19.44.35214.0、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64 和 CMake / CTest 3.24.2，依首次 T07 的环境和命令从根配置。使用 `packages/googletest-v1.14.0.tar.gz` 的固定 SHA-256 `8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7`。新目录 `$build` 为 `.build/t02b-final-independent-7b506eda`，日志均在其 `acceptance/`。原 T07 和 T07e 的命令、失败记录和归因另存，原二进制本轮直接复现仍分别退出 1，句柄增量分别为 5 和 7，失败输出后线程增量为 1。

```powershell
$filter = '^core\.(PipeValidation|PipeCodec|PipeSession|PipeLifetime|InputFreshness|VoiceDeferred)\.'
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    $test = "$build/tests/$mode/motedeck_core_tests.exe"
    & $test --gtest_list_tests
    ctest --test-dir $build -C $mode -N
    ctest --test-dir $build -C $mode -N -R $filter
    & $test --motedeck-ipc-count-control
    & $test --motedeck-ipc-output-probe
    foreach ($trial in 1..3) {
        & $test --motedeck-ipc-rng-control
        ctest --test-dir $build -C $mode -R '^core\.PipeValidation\.LocalWindowsPairs$' -V --output-on-failure --no-tests=error
    }
    & $test --gtest_filter=PipeValidation.LocalWindowsPairs --gtest_repeat=3
    & $test '--gtest_filter=PipeValidation.*:PipeCodec.*:PipeSession.*:PipeLifetime.*:InputFreshness.*:VoiceDeferred.*'
    ctest --test-dir $build -C $mode -R $filter --output-on-failure --no-tests=error
    ctest --test-dir $build -C $mode -R $filter -V --output-on-failure --no-tests=error
    ctest --test-dir $build -C $mode -R '^core\.(PipeLifetime\.OrderlyStop|PipeValidation\.(SafeDiagnostics|UnassociatedProtocolRejection))$' --output-on-failure --no-tests=error
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
}
```

#### A · 构建、发现、输出和回归

根配置与两次构建均退出 0。双配置均生成四入口、七个静态库及四个测试程序。Release 四个入口各生成同名 PDB，Qt 静态启动库另有四条原已存在的 `LNK4099`，均指缺少 `qtmain.pdb`。构建摘要重复列出这四条。Debug 无构建警告。生产静态 IPC 库的 `dumpbin /linkermember:2`、`/symbols` 和两配置实际链接行确认，生产工厂为 `makeWindowsIpc`，自选管道工厂、测试映像、私有入口和观测器只进入核心测试。核心测试各只有一个私有 `main`，链接固定档案的 `gtest.lib`，其余测试入口沿用原目标。见 `configure.log`、`*-build.log`、`*-artifacts.log`、`final-link-isolation.log`、`*-symbols.log` 和 `*-ipc-production-linkermember.log`。

| Release 文件 | 本轮字节数 | 004 基线字节数 | 差值 |
| --- | ---: | ---: | ---: |
| `MoteDeckWidget.exe` | 20,480 | 20,480 | 0 |
| `MoteDeckService.exe` | 14,848 | 14,848 | 0 |
| `MoteDeckReceiver.exe` | 14,336 | 14,336 | 0 |
| `MoteDeckWatchdog.exe` | 14,336 | 14,336 | 0 |
| `motedeck_ipc.lib` | 2,372,634 | 18,230 | +2,354,404 |

四个入口相对 004 和首轮 006 的导入集合一致。核心测试当前为 786,432 字节，较 T07e 增加 9,216 字节，导入集合一致。相对 004，核心测试的 `ADVAPI32.dll` 和 `BCRYPT.dll` 分别用于 Windows 身份和 DACL 核对、系统随机源。静态 IPC 库较 T07e 体积增加 36 字节。Release 对照证据见 `final-Release-size-import-delta.log` 及 `*-deps.log`。

原生发现每配置 23 个核心用例，CTest 每配置发现并通过相同的 47/47 项，分组 core 23/23、buttons 1/1、ui 1/1、diagnostics 22/22。IPC 筛选、详细运行及测试程序直接运行各 20/20，无缺项、跳过或超时。逐名与首次 T07 对照一致，三个专用入口均未混入正常发现。两条子进程输出流逐行检查，直接运行 IPC 207 行、CTest 详细运行的子进程 226 行。每配置分别核对合成标记、真实路径形态、原值、指针和启动横幅，禁出内容及未识别行均为零。CTest 单独统计 60 行命令、目录和超时工具元数据。见 `*-final-command-status.log`、`*-ctest-*-discovery.log`、`*-direct-ipc.log`、`*-ipc-verbose.log` 与 `*-full-regression-passed.log`。

每配置在干净环境和继承 `GTEST_TOTAL_SHARDS=2`、`GTEST_SHARD_INDEX=1` 及合成分片状态文件路径的环境下，分别运行空白及受限失败。空白各退出 0，三次均为 57 句柄 / 4 线程，快照取得及关数逐点为 1、2、3，其他资源零取得。受限失败各退出 1，恰运行一个用例，依次报告位置 1、2、3、4，前三个非致命，第四个致命，零跳过。三个专用入口在继承分片时均执行，均无状态文件。随机入口与发现、空白、重复随机入口或失败入口组合的四个参数负例均退出 2，只输出受控拒绝。普通分片的两种索引各执行一个预期用例，两个索引各覆盖不同的一项。详细证据见 `*-count-control-*.log`、`*-output-probe-*.log`、`*-rng-control-inherited-shard.log`、`*-invalid-combination-*.log` 及 `*-ordinary-shard-*.log`。

#### B · 合成角色及诊断

每配置以下 19/19 项通过，逐名与 [B](#b--第一阶段正常-googletest) 的检查相符。B5 另单独执行，两个端点各一次正常连接、正常断开及最终关闭，关联诊断按本端因果顺序，合成实体在诊断及输出中零命中。用例、配置及命令证据见 `*-ipc-plain-passed.log`、`*-ipc-verbose.log`、`*-b5-passed.log` 和 `final-independent-crosscheck.log`。

| 组 | Debug / Release | 实测核对 |
| --- | --- | --- |
| B1 | 各 2/2 | 五对通道、四步握手、两种查询和无第六种通道。 |
| B2 | 各 2/2 | 基础头、扩展、全部控制及两种固定进度样本。 |
| B3 | 各 2/2 | 绑定及三份完整快照，单键、双键和全松开。 |
| B4 | 各 1/1 | 发布、接收和模拟消费保留原采集时间。 |
| B5 | 各 3/3 | 正常停收、双端诊断、早到回复和拒绝无关联。 |
| B6 | 各 1/1 | 登记、绑定、两类进度、健康重连及撤销。 |
| B7 | 各 4/4 | 未受理、写前取消、明确拒绝、旧凭据及就绪时序。 |
| B8 | 各 1/1 | 重连的同请求号、不同诊断号及同轮四条诊断。 |
| B9 | 各 1/1 | 未绑定许可丢失自动停收，已放行仍能交付。 |
| B10 | 各 2/2 | 无编号降级和恢复顺序，内部权限边界编译检查。 |

#### C · 随机源分段、真实管道及归还

两配置各三个新的随机源对照，另各一轮继承分片。每个进程恰运行一次，退出 0，五样点均有效，50 条逐类记录只含临时线程快照的取得及配对归还，IPC 资源与会话工作线程均为零。相邻读数分别给出主线程 +4 和短线程 +1，线程增量各为零，两次重复调用均为 0 增长。专用用例中，完全相等通过，端点多句柄、多线程、少句柄、无效读数、后轮起点偏移及合计相同但两段分配不同均按负例拒绝。独立对照与新进程 C 各自首轮逐段比较，两段均匹配。见 `*-rng-control-*.log`、`final-independent-crosscheck.log`。

两配置分别以三个新 CTest 进程各跑一轮，再以一个直接调用在同一进程连续完成三轮。12 轮全部退出 0，各记录 15 个有效样点和 150 条逐类记录。下表为句柄 / 线程，两个终点分别比较本轮就绪值及本进程首次固定值。每轮的五通道活跃和健康重连四个样点也已保留。证据见 `*-cold-C-*.log`、`*-same-process-C-three.log`、`*-final-resource-summary.log` 和 `final-independent-crosscheck.log`。

| 运行方式，两配置一致 | 冷起点 | 主调用后 | 辅助线程归还后 | 命名、五对析构及两个终点各自 |
| --- | ---: | ---: | ---: | ---: |
| 随机源独立对照，各三次并另验分片 | 57 / 4 | 61 / 4 | 62 / 4 | 两次重复随机调用后各 62 / 4 |
| 新 CTest 进程，各三轮 | 59 / 4 | 63 / 4 | 64 / 4 | 64 / 4 |
| 同进程第 1 轮 | 57 / 4 | 61 / 4 | 62 / 4 | 62 / 4 |
| 同进程第 2、3 轮 | 62 / 4 | 62 / 4 | 62 / 4 | 62 / 4 |

两个终点仍持四份已失效视图，`WaitClosed` 时会话对象仍在。每个终点的成功取得及成功归还数逐类相等。管道 33，唤醒、连接、读及写事件各 28，进程证据 30，令牌 58，映像文件 60，线程监测 18，两个终点的线程快照累计为 14 和 15。18 / 18 会话线程已退出，观察错误、关闭失败、在用和重复关闭均为零。原始传输同名重开、真实身份、双向消息边界与完整字节、两轮登记绑定快照及停收撤销均通过。受控命名和真实管道建立、释放均在采完前两段随机源增量后发生。各终点对于已测出的本进程初始增量均无额外增长。

**结论。** T07f4 对 T07e 的定向复验及最终 T07 完整 A–C 均为 `PASS`，已回填 002 T02b。四进程权限和实际日志随 T02c 联调。第二阶段 D 及实机仍按对应任务验证。待提交范围为本节上方 35 项受审文件和 006、002 的两份任务清单，共 37 项。逐路径见 `verified-submission-paths.log`。

### 逐项验收

各单元格执行后补上版本、实际命令或操作、配置、期望与实测计数、结论、失败原因及证据位置。A 含调试和发布两种配置，B、C、D 逐个用例分别记录。待审和待验证均为进度。

| 006 验收项 | 第一阶段正常路径 | 第二阶段边界和回归 |
| --- | --- | --- |
| AC-01 | B1、C 两配置通过，五对端点和无语音通信已核对。 | D1、A 待验证 |
| AC-02 | B1、C 两配置通过，真实管道的本地身份、消息边界与同名重开已核对。 | D1、D4 待验证 |
| AC-03 | B1、B2、C 两配置通过，四步握手、控制请求和答复及固定字节样本已核对。 | D1、D2 待验证 |
| AC-04 | B2、B3、B5、B6、B9、C 两配置通过，消息方向、关联、进度及各路径完成计数相符。 | D2、D3、D4 待验证 |
| AC-05 | B3、C 两配置通过，绑定后的整帧快照及全松开完整交付。 | D2、D3 待验证 |
| AC-06 | B4 两配置通过，最终执行前时效留 002 对应任务。 | D3、D4 待验证 |
| AC-07 | B5、B6、B7、B9、C 两配置通过，双端关闭、两终点与逐类资源均满足受审标准。 | D2、D3、D4 待验证 |
| AC-08 | A、B5、B7、B8、B10、C 两配置通过，生产工厂隔离、受限输出和诊断隐私通过。 | D1–D4、A 待验证 |
| AC-09 | B7 两配置通过。 | D2、A 待验证 |
| AC-10 | B2、B5、B8、B10、C 两配置通过，回显、重连独立编号、降级和关闭诊断满足正常路径。 | D1、D2、A 待验证 |
| AC-11 | B7、B10 两配置通过，内部权限边界的编译期检查通过。 | D2、A 待验证 |

**后续交接。** [002](../002-client-architecture/tasks.md) T02c 的四进程与实际日志待联调，T06、T08c 的执行前时效及 T07 的输入释放待验证，T11、T15–T18 的真实遥控器、输入后端与桌面行为待实测。006 不单列设备实机通过结论，不以库级结果替代以上各项。

## 修订 R · 两项独立交付

本节编号仅对应[需求的修订 R](spec.md)与[方案的修订 R](plan.md)。与前文历次审查意见中的编号分别记录。起草基准 `b0fb508`，增补前 spec、plan、tasks 的 SHA-256 前 12 位依次为 `4B35748D88E7`、`E097226E5FF6`、`9A5C969146E4`。原 T07f4 与最终 T07 记录仍只证明原版本。修订依据为 [009 B 代码审查](../009-process-integration/tasks.md) 的查询失效与本地回收两项缺口。方案审查时核对双方实际修订版本，不以此处约定代替 009 的实施或验收。

两项各以原 T07 已验 v2 为基础，分别按 [002 的岗位顺序](../002-client-architecture/plan.md) 完成设计、独立方案审查、实施、全新独立代码审查和另一位独立验证。无交叉实施前置。方案与代码分开交付，每项仅提交本次实现、对应测试和验收记录，两个实现不得合并成一次提交。若另一项先落库，后续在新基准核对公共文件的增量并在实际提交版本上完成审查、验证。不得直接覆盖另一项的工作。两项均不等待 009 B 代码通过或运行验收。009 使用哪项接口，先核对该项已提交的实物和验收版本。

### R1 · 查询连接视图

- [x] R1-01 · R1 AC-01 至 AC-03 · 前置为原 T07 通过及本项和 009 查询修订三份文档齐备。独立方案审查人对照 `State::open`、`establish`、`closingLocked`、`dispatchPending`、009 的发布与消费时点及下表反例，核实候选、活动、退役和原回调的关系。记录现版范围、摘要及结论，`PASS` 后才实施。
- [x] R1-02 · R1 AC-01 至 AC-03 · 依赖 R1-01。仅在 `src/ipc/channel/` 的 `channel_session.h/.cpp`、`channel_state.h`、`channel_worker.cpp` 和 `tests/ipc/` 的 `pipe_session_tests.cpp`、`pipe_fixtures.h`、`windows_pipe_tests.cpp` 中按需实施。交付两类端点的只读视图、原子转换、下表测试源和真实 C 保留视图检查。自查无锁读取、失败回滚、各退出路径、锁序及旧连接存活边界。列出改动及摘要，能独立复审才交接。
- [x] R1-03 · R1 AC-01 至 AC-03 · 依赖 R1-02。独立审查本项实现及测试。逐条查生成和退役是否与本端状态同次裁决，旧回调是否仍按原顺序结算，读取是否不触及已销毁对象，真实 C 与原接收控制是否保持原检查。记录本项代码版本，`PASS` 后交验证。
- [ ] R1-04 · R1 AC-01 至 AC-03 · 依赖 R1-03 通过。独立验证人按下表及本节共同方法完成双配置专项、原 IPC、真实 C 和全量回归。按 AC 记录实测次数、证据和差异。全部必需项通过才交付 009 的查询修订。实际角色和 GUI 的轮次判断由 009 另验。

| 验收项与测试 | 操作和通过条件 |
| --- | --- |
| R1 AC-01 · `PipeSession.QueryConnectionLifecycle` | 两类查询的创建端和连接端分别取值。打开前、无效描述未受理、未打开即关及其他三通道均为空。截住接入或握手，已受理即取得非零代次的 Opening，active 为假。重复 open 不更换对象。继续握手，暂停分派时已 Active，恢复后与就绪及两种请求句柄同代。另在候选时取消及验身失败，均直接退役，零次就绪。 |
| R1 AC-02 · `PipeSession.QueryReplyAfterRetirement` | 对 Management、Settings 分别经真实编解码交付确定答复。暂停客户端分派，等替身在取走回复后收到同端下一次读请求，证明原应答已处理。分别主动关闭、让传输报告断开，未分派关闭时旧视图已退役。恢复后恰一次原柄 Replied，值仍匹配，读取视图为假，随后一次最终关闭。另在已就绪未分派时关闭，迟到就绪也不能重新激活。对照未关闭时同样一次答复且视图有效。 |
| R1 AC-03 · `PipeLifetime.QueryConnectionRetention`、`PipeValidation.LocalWindowsPairs` | 模拟角色交出已核实的查询结果，再关闭相应端点并在另一消费点复核。逐一关闭其中一条，另一条仍有效，独立控制流仍可交付。重开同种通道，新对象和代次均不同，旧对象在会话销毁后仍为 Retired。真实 C 额外保留两类各两端共四份查询视图至场景销毁之后，核对代次、有效到退役及两处回收，原四份失效进度视图和全部计数判据不变。 |

### R2 · 本地传输排空结果

- [ ] R2-01 · R2 AC-01 至 AC-03 · 前置为原 T07 通过及本项和 009 清理修订三份文档齐备。独立方案审查人核对 `cancelAndDrain`、`closeWorker`、`finishDiagnosticsLocked`、Idle 关闭、`waitClosed` 及 009 管理线程取值时点，逐项检查下表。记录现版范围、摘要和结论，`PASS` 后才实施。
- [ ] R2-02 · R2 AC-01 至 AC-03 · 依赖 R2-01。仅在 `src/ipc/channel/` 的 `channel_session.h/.cpp`、`channel_state.h`、`channel_worker.cpp` 及 `tests/ipc/pipe_session_tests.cpp` 中实施。交付独立结果、发布点、下表用例和共享真实会话的结果核对。自查每个分支的首因和实际排空值、等待超时、重复读取及通知次数，附清单和摘要。不得改动 Windows 清理规则或以测试替身取代真实管道。
- [ ] R2-03 · R2 AC-01 至 AC-03 · 依赖 R2-02。独立审查结果是否只来自实际排空且在首次成功等待时发布，覆盖无工作线程、候选、异常退出及析构。检查测试是否把两个不同错误混为一个、是否真正完成替身回收和真实 C 验证。记录代码版本，`PASS` 后交验证。
- [ ] R2-04 · R2 AC-01 至 AC-03 · 依赖 R2-03 通过。独立验证人按下表及共同方法完成双配置专项、原 IPC、真实 C 和全量回归。逐项记录初始故障、清理结果、实际调用和通知计数的匹配情况。全部必需项通过才交付 009 的清理修订，日志落盘及进程退出由 009 另验。

| 验收项与测试 | 操作和通过条件 |
| --- | --- |
| R2 AC-01 · `PipeLifetime.LocalDrainPublication` | 未打开直接关闭，分派且等待完成后为 NotRun。正常会话交付一次普通请求，专用接收器暂存其容量凭据，完成答复并正常关闭。即使已收到最终通知，等待零时长仍为 Timeout，结果为空。归还后首次 Complete 才能读到 Succeeded。重复等待及读取一致。另将本端排空返回改为非零复核同一发布边界，结果为 Failed。 |
| R2 AC-02 · `PipeLifetime.LocalDrainFirstCause` | 替身先完成正常归还再返回预定的本地排空码。保持双端关闭门，排空失败时已就绪端为 Disconnect / Failed / Transport，排空独立失败。另让读取先报传输故障，再分别返回不同的非零排空码、零。两例原诊断均保持第一个错误，排空各为 Failed 且为第二个码、Succeeded 且为零。再在握手前主动关闭已受理候选，令排空失败，只有一次 Connect / Failed / Closed、零次 Disconnect，本地仍为实际 Failed。分别在内存比较两个错误码。 |
| R2 AC-03 · `PipeLifetime.LocalDrainOnce`、`PipeValidation.LocalWindowsPairs` | 对照替身的工作线程排空调用数、原完成及最终通知次数。多次 close、等待、读取及后续新连接不得多发通知或覆盖旧值。真实 C 的共享五通道场景在所有会话 Complete 后、第一终点采样前逐一取值，覆盖九对共 18 个端点，均为 Succeeded 且无码。保留两处采样之间无新断言输出、真实系统回收和逐类归还检查。 |

### R 的独立验收方法与记录

1. 每项在各自受审版本和全新目录按本页 A、B、C 及[最终 T07 的命令](#t07f4-与最终-t07-独立验收)执行。目录前缀分别用 `t02b-r1-`、`t02b-r2-`，下列专项筛选在 A 的每个配置构建完成后额外用于 `ctest --test-dir $build -C $mode -N -R $caseFilter` 和 `ctest --test-dir $build -C $mode -R $caseFilter --output-on-failure --no-tests=error`。按实际用例展开逐名核对，禁止只跑共享 C 或沿用另项结果。
2. 采用明确的事件和有界同步点，不能用固定睡眠或日志顺序推断处理完成。超时判失败并解除测试等待，仍归还容量、回收线程。保留原 IPC 20 项及当前基准全量测试，实际新增项按名另列。每项均核实正常与故意失败两条输出流、分片隔离、三个专用入口及零敏感原值。测试原值先作布尔比对。两配置分别执行 C 的三个新进程及同进程三轮、无 IPC 对照和阶段等式，保留每轮 15 个样点、150 条逐类记录、两处终点以及 18/18 工作线程退出。不得通过移动基准或放宽退出检查验收。
3. 本轮只执行上述定向场景与 A–C。集中失联、故障注入和长期稳定性仍按 D 验收，真实角色与硬件结果分别留给 009 和 002。每项附配置、工具版本、实际命令、发现和通过数、产物、Release 差值、证据位置及未通过原因。记录日期、各岗位、基准、相对文件清单及文件摘要。审查仅用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`，修订回最早受影响环节。单项有阻塞不取消另一项。

专项筛选按当前修订单独选择，均应发现上表列出的三项定向测试及共享的真实管道用例。

- R1 使用 `$caseFilter = '^core\.(PipeSession\.(QueryConnectionLifecycle|QueryReplyAfterRetirement)|PipeLifetime\.QueryConnectionRetention|PipeValidation\.LocalWindowsPairs)$'`。
- R2 使用 `$caseFilter = '^core\.(PipeLifetime\.(LocalDrainPublication|LocalDrainFirstCause|LocalDrainOnce)|PipeValidation\.LocalWindowsPairs)$'`。

| 本次独立交付 | 方案审查 | 代码审查 | 独立验证与 AC 记录 |
| --- | --- | --- | --- |
| R1 | `review_006r`，R1-01 `PASS`，见下方基线 | `code_review_006r1`，R1-03 `PASS` | `verify_006r1`，R1-04 `BLOCKED`，见下方首次 C 失败 |
| R2 | 待 R2-01 | 待 R2-03 | R2 AC-01、AC-02、AC-03 待 R2-04 |

### R1 · 方案审查基线

2026-12-27，独立审查人 `review_006r` 对基准 `b0fb508` 的 R1-01 给出 `PASS`。受审 006 的 spec、plan、tasks 的 SHA-256 前 12 位依次为 `C0F8151994AB`、`C350063CC0CA`、`F6FF3F9CBF7C`。审查参照的 009 草稿三件套前缀依次为 `3E8A87C52CA6`、`3397801D891F`、`FC5EF10E2D5A`，009 的完整修订与结论另行审查。实施范围为 R1 的两类查询视图及对应的替身测试和真实管道保留视图检查。

### R1 · 实施与交审记录

2026-12-27，实施人 Sol（`implement_006r1`）在隔离工作树以 `b0fb508` 为基准交付 R1-02。下列路径相对 `apps/windows/motedeck-cpp/`。完整 SHA-256、仓库相对路径及文档摘要见隔离构建证据目录的 `r1-02-manifest.sha256`。本记录为实施自查，R1-03 代码审查和 R1-04 独立验收均待执行。

| 文件 | SHA-256 前 12 位 |
| --- | --- |
| `src/ipc/channel/channel_session.cpp` | `2705DE8AE731` |
| `src/ipc/channel/channel_session.h` | `69D96D8BA4C6` |
| `src/ipc/channel/channel_state.h` | `A8469D46B980` |
| `src/ipc/channel/channel_worker.cpp` | `4FBA58A68AD5` |
| `tests/ipc/pipe_fixtures.h` | `73A7260F2286` |
| `tests/ipc/pipe_session_tests.cpp` | `2423B0B3FFC7` |
| `tests/ipc/windows_pipe_tests.cpp` | `DED5B1A0F897` |

- 查询视图固定保存通道、打开代次与编译期保证始终无锁的原子状态。共享引用在会话锁内复制，外部读取只用不可变字段及 acquire 状态读。视图无反向引用，仅会话 State 可创建及用 release 写状态。
- 描述或代次无效时保持原未受理行为。对象分配或线程启动抛出异常时，局部引用销毁，锁内退回 Idle 并返回 Busy。失败路径按代码检查，未注入分配和线程启动故障。查询视图随本端就绪裁决发布 Active，候选取消、验身失败、通信故障、主动关闭及工作线程异常均经 `closingLocked` 退役。原析构约束保留，退役后端点销毁不影响外部读值。锁序自查覆盖 `State::open`、`establish`、`closingLocked`、`dispatchPending` 和 `closeWorker`。已承诺的就绪与回复按原顺序分派。
- 使用 VS 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、Qt 5.13.2 MSVC x64、CMake / CTest 3.24.2 及原固定 GoogleTest v1.14.0 本地归档。从隔离树根目录按 A 和 R1 的筛选配置 `.build/t02b-r1-implement` 并执行 `cmake --build $build --config $mode --parallel 8`。分配置执行 `ctest --test-dir $build -C $mode -N -R $caseFilter`、`ctest --test-dir $build -C $mode -R $caseFilter -V --output-on-failure --no-tests=error`、A 的 IPC 筛选及全量回归。Debug / Release 各发现并通过专项 4/4、IPC 23/23（原 20 项逐名相符）、全量 132/132。构建、发现、用例和各配置的输出证据均在 `acceptance/`。
- AC-01 自查覆盖两类查询两端的 Opening / Active、就绪和请求句柄同代、重复打开、未受理、未打开即关、其他通道、候选取消和身份失败。AC-02 对每类查询各验证一轮正常答复、一轮本端关闭和一轮传输断开，客户端分派等待下一次实际读请求后才继续。逐轮核对原柄、原答复、单次完成和最后关闭，另验迟到的就绪回调。AC-03 模拟结果发布和延迟消费，分别关闭 Settings 和 Management 后复核其他查询，真实编解码交付接收控制快照，新代建立及会话销毁后复核旧视图。
- 真实 C 每配置以三次新 CTest 进程和一次同进程三轮额外运行，共 12 轮通过。每轮保留四份查询视图及四份进度视图，15 个有效采样点、150 条逐类回收记录、两个终点均有 18/18 会话线程退出及零未归还资源。两阶段随机源增量为 +4 与 +1 句柄，线程均无增量，两个终点分别等于对应就绪值。空白、受限失败及随机源三个专用入口均按预期退出，继承分片时无状态文件。两种普通分片各命中一项指定测试，四种参数冲突各退出 2。直接 IPC 标准输出 213 行、CTest 子进程 235 行，均为受控格式。独立捕获的标准错误流为空，受限失败各有四个预期位置。见 `run-controls.ps1`、`*-control-*-status.log` 或 `*-control-status.log`、`*-cold-C-*.log`、`*-same-process-C-three.stdout.log` 及 `evidence-crosscheck.log`。
- 用同工具链构建的 `b0fb508` Release 作体积及 DLL 导入对照。四程序字节数及 DLL 导入集合相同。`motedeck_ipc.lib` 增加 23,942 字节，核心测试程序增加 71,168 字节且 DLL 导入集合相同。两配置生产 IPC 库均含生产工厂，合成工厂与观测器符号零命中。Release 的 `LNK4099` 仍指 Qt 的 `qtmain.pdb`。见 `Release-artifacts.log`、`*-dependents.log` 及 `*-ipc-production-linkermember.log`。

### R1 · 独立代码审查

2026-12-27，`code_review_006r1` 对基准 `b0fb508` 上的 R1-03 给出 `PASS`。审查版本为上表七个实现及测试文件，006 的 spec、plan、交审 tasks 的 SHA-256 前 12 位依次为 `C0F8151994AB`、`C350063CC0CA`、`B751C3D505AF`。交审 `r1-02-manifest.sha256` 的 SHA-256 为 `805AFFD7FD6A34E263915C766F96921AB365680603CBB355E1B2438EA65FE317`。独立验证开工时核对 10/10 文件摘要。

### R1 · 独立验收

2026-12-27，独立验证人 Sol（`verify_006r1`）从 `b0fb508` 的隔离工作树在全新 `.build/t02b-r1-verify` 运行。普通权限 Windows x64，VS 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、Qt 5.13.2 MSVC x64、CMake / CTest 3.24.2。GoogleTest v1.14.0 归档只读引用，SHA-256 为 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`。下列日志均在该目录的 `acceptance/`。用 `cmake -S . -B $build -G 'Visual Studio 17 2022' -A x64 -T v143`，设置 `CMAKE_PREFIX_PATH`、`BUILD_TESTING=ON` 与 `MOTEDECK_GTEST_ARCHIVE` 后配置，用 `cmake --build $build --config $mode --parallel 8` 逐配置构建。执行 A–C 和 R1 的发现、CTest 与原生调用，实际命令及退出码见 `run-formal.ps1` 和 `*-command-status.log`。

| 验收项 | 结果与证据 |
| --- | --- |
| R1 AC-01 | `PipeSession.QueryConnectionLifecycle` 双配置通过。核对两类查询两端的准入、候选、就绪前分派暂停、原代次及重复打开。候选取消和验身失败退役，原三通道和未受理均为空。 |
| R1 AC-02 | `PipeSession.QueryReplyAfterRetirement` 双配置通过。两类通道各核对正常、主动关闭、传输断开三种答复，在下一次实际读请求之后才分派。一份原答复按原柄完成，关闭通知在后。已退役的视图在迟到的就绪和答复交付时保持失效。 |
| R1 AC-03 | `PipeLifetime.QueryConnectionRetention` 双配置通过。分别关闭两条查询并复核另一条，原接收控制快照仍交付。重开与销毁后核对新代和旧对象。真实 C 在完成采样的轮次保留两类各两端共四份查询视图和原四份进度视图，核对两处终点；Debug 首次专项的一轮 C 未取得终点，故正式验收项未通过。 |

**A、B 与专项。** 两配置发现专项各 4 项，Debug 首次 3/4，Release 4/4。两配置原 IPC 20 项逐名存在，连同新增三项，普通 CTest、详细 CTest、直接调用均各 23/23，B5 定向各 3/3。新构建 `b0fb508` 的 129 个基准用例逐名保留，两配置全量各 132/132。每配置直接 IPC 输出 213 行、CTest 详细 IPC 的子进程输出 235 行，逐行核对受控字段及合成原值零命中。17 份分流捕获的标准错误文件均为空。空白对照各三点相等。受限失败检查单项运行，四处检查依序失败并退出 1。三个专用入口继承分片仍各恰运行一次且不产生状态文件；普通两种分片分别命中规定用例，四种参数冲突各退出 2。原生及 CTest 常规发现均无专用入口。见 `*-discovery.log`、`*-regression.log`、`*-ipc-verbose.log`、`*-b5.log`、`*-r1.log` 和 `evidence-crosscheck.log`。

**C 逐类回收与首次失败。** 两配置各三个新 CTest 进程与同进程三轮均通过，合计 12 轮。每轮 15 个有效样点、150 条逐类记录，两个终点均有 18/18 会话线程退出，关闭失败、重复关闭、在用和观测错误均为零。管道 33，唤醒、连接、读及写事件各 28，进程证据 30，令牌 58，映像 60，线程监测 18；配对归还数相等，两终点线程快照各为 14、15。干净及继承分片的无 IPC 随机源对照中，两段句柄实测增量各为 +4、+1，线程各零增量，在上述每个新进程首轮和同进程首轮逐段一致。重复轮次的三个起点保持首次固定值，空闲点和两终点严格等于相应基准。

Debug 首次正式专项 `Debug-r1.log` 中，`LocalWindowsPairs` 在真实命名及 IPC 启动前只取得 3/15 个样点。`ColdStart`、`MainRandomReady`、`WorkerRandomReady` 分别为 69/2、73/3、74/3（句柄/线程）。三点有效，观测记录中会话工作线程启动、退出各为零。既有第 8 节要求两个独立随机源区间的线程总量严格等于冷起点。本次首段净增一条线程，触发 `validStartingTotals`（检查 469）和样点数检查（164），CTest 退出 8。本次未到两个终点，不能作为本轮回收实证。差异出现在 R1 改动之前的原有测量路径，线程来源及变化条件尚无证据。保留首次输出及原始判据。

正式矩阵后顺序交错补测 R1 Debug、R1 Release 和同工具链全新构建的 `b0fb508` Release。各三次无 IPC 随机源对照、六次全新 CTest 真实 C 均退出 0，逐段和两终点均满足原判据，线程净增未复现。这些结果保留为补充对照，首次失败仍计入 R1-04。见 `quiet-control/status.log`、`quiet-control/*-c-*.log` 及 `evidence-crosscheck.log`。

**产物与依赖。** 两配置各四个入口、12 个生产静态库、9 个测试程序，Release 有四个同名产品 PDB。四个 Release 入口的字节数依次为 Widget 314,368、Service 309,248、Receiver 219,136、Watchdog 219,136，与两个基线的 DLL 导入集合和体积均一致。两份发布译本的字节和摘要一致。`motedeck_ipc.lib` 为 2,397,836 字节，较全新归档路径构建基线多 20,834 字节，较原同源路径基线多 23,906 字节。核心测试程序 858,112 字节，分别多 68,608、71,168 字节，DLL 导入不变。静态库与测试程序的两种路径实测差值分别记录。生产库符号仅有固定工厂作为外部创建入口，自选工厂、观测器和测试入口在核心测试链接边界内。Release 仍有 Qt `qtmain.pdb` 的 `LNK4099`。见 `Release-artifacts.log`、`Release-dll-summary.log`、`*-ipc-linkermember.log`、`link-isolation.log` 及 `*-build.log`。

**结论。** R1-04 为 `BLOCKED`，阻塞项为原资源测量分段判据的首次失败。按原规范保留失败并交方案与实施方查明来源。009 的角色和 GUI 验收、第二阶段 D 及硬件按原任务验收。

## T07g · 冷启动线程变化的证据与重新验收

本项承接 [006 AC-07、AC-08 及 T07g](spec.md)、[方案第 7、8 节和 T07g](plan.md)。独立基准为干净 `b0fb508`。R1 为另行交付的 Management、Settings 查询连接视图及其测试。R2 为排空结果。T07g 不以两者实施、提交或通过为前置。

### 已取得的证据和未决事项

- R1-04 首次独立 Debug 专项 `PipeValidation.LocalWindowsPairs` 未通过。该隔离树的 `.build/t02b-r1-verify/acceptance/Debug-r1.log` SHA-256 前缀为 `BDB2359097F4`，Debug 程序、PDB 为 `5105EAA5ED52`、`CD87316F96DB`。返回 8 的是 CTest。三个有效点为 69/2、73/3、74/3（句柄/线程），30 条逐类记录中仅有快照，通信工作线程均为 0/0。检查 164 对应 3/15，469 对应拒绝起始条件，均在真实命名前。首败缺两个终点，保留失败。原 R1-04 记录为 `BLOCKED`。
- 独立验证人 `verify_006r1` 已补足同机普通权限的原配置 Debug 对照。证据位于同一隔离树 `.build/t02b-r1-t07e/acceptance/`。新构建 `b0fb508` 的程序、PDB 为 `6EE1389BB612`、`619B71D43970`。基线和原 R1 各三次空白、三次无 IPC 随机对照、六次单独 C 和六次按原专项筛选，全部退出 0。基线专项只含共享 C。24 个 C 均为 69/4、73/4、74/4，两终点 74/4，18/18 退出。基线无 IPC 对照中有一次三点线程均为 3。跨进程绝对数不同，未复现同一进程内首段净增。`crosscheck.log` 为 `91EF6A32A0E7`，`command-status.log` 为 `341EED458177`，`preserved-before.sha256` 和 `preserved-after.sha256` 均为 `DB0FFC2A1116`。当时 14/14 项一致，含原三份文档、七项候选、交审清单及首败程序、PDB 和日志。
- 本增补前的三份文档前缀为 `C0F8151994AB`、`C350063CC0CA`、`1A10CF273FE2`。增补后按标题之前的原始字节核对旧文档，其他 11 项仍直接核对。保留上述全部证据，不重写摘要或日志。未取得历史线程成员、创建方和生存期，不能从三点总量恢复。

### 独立交付顺序

- [ ] T07g1 · T07g AC-01 至 AC-03 · 独立方案审查。依赖原 T07 通过及本项三份增补齐备。按下文移入干净基准并核对仅追加三段。对照首败、补证、原 `randomGrowth` 和 `validStartingTotals`、两种对照、下表反例及重新验收条件。记录基线、两套文档摘要和结论。审查通过才实施。
- [ ] T07g2 · T07g AC-01 至 AC-03 · 依赖 T07g1 通过。实施人只改独立基准的 `apps/windows/motedeck-cpp/tests/ipc/windows_pipe_tests.cpp`。交付原枚举内的成员记录、共同判定和放行函数、受限差异证据及下表两个 GoogleTest。提交实施自查范围、环境、实际命令、测试源及记录摘要交审。不得引入 R1 的查询视图、测试或夹具。
- [ ] T07g3 · T07g AC-01 至 AC-03 · 依赖 T07g2。全新独立代码审查人逐分支核实原总量与所有权检查未删减，三个点间无新增观察调用，失败先保存摘要、仍以真实失败退出，反例确实共用进入真实命名前的放行判断。核对锁、线程收尾、未知成员、计数不足、隐私及旧版差异。记录受审范围和摘要。
- [ ] T07g4 · T07g AC-01 至 AC-03 · 依赖 T07g3 通过。另一位独立验证人按下表和固定矩阵执行。逐 AC 记录反例的实际成员数、两种判定和准入次数、受控线程退出、真实 IPC 回归及所有失败。按下文选择交付结论。独立基准上的 T07g 通过后单独交付该测试增量及记录，不并入 R1 实现提交。
- [ ] T07g5 · T07g AC-03、原 AC-07、AC-08、R1 AC-01 至 AC-03 · 依赖 T07g4 通过及独立验收人明确记录允许重验。仅在另一个以已验 T07g 为基线的干净交付树重放原 R1 七项。重新审查合版实物，另一独立验证人执行全套新 R1-04。R1 自己的实施、审查、验收和提交清单另记。此项不作为 T07g 独立提交的前置。

**增量提取。** 在三个文件分别匹配唯一的独占行二级标题（标题正文为“冷启动线程变化的证据与重新验收”，编号为 T07g），截取该行前的一个 LF 起至本次提交审查的文档末尾，保留末尾换行。三个前缀按上文原文摘要核对。独立树中依次将三个增量追加到干净 `b0fb508` 的 `spec.md`、`plan.md`、`tasks.md`，原三份 SHA-256 前 12 位依次为 `4B35748D88E7`、`E097226E5FF6`、`9A5C969146E4`。不得复制查询候选中的其他章节或替换已有文件。方案与实现分开交付。后续合版保留两边已审章节及真实记录，按原始基线重放增量，避免重复追加 T07g。

### 确定性检查

| 编号与测试 | 操作、证据和通过条件 |
| --- | --- |
| T07g AC-01、AC-02 · `PipeValidation.ColdStartReplay` | 逐点重建首败有效性、快照 1/1、2/2、3/3、其余零和原三组总量。历史成员输入为空，原判定必须独立拒绝，首段线程不等、次段相等，完整新判定也拒绝，准入次数零。不能因缺成员而短路原原因。保持其余值，线程改成 2、2、2 并补一致合成集合，判定通过且后续计数一次。再分别只改主调用后或辅助调用后线程数、减少某段句柄、快照有效位、观测失败、残留资源、固定基准或后轮起点，逐个拒绝。 |
| T07g AC-01 · 同一回放 | 合成相同成员不同顺序、增加、减少、相同总数替换、先增加后替换和两段抵销，逐段核对交集、双向差集和首段新增留存。仅次序不同可通过。枚举不全、重复、漏调用线程、记录与总量不符、缺点、容量恰满和超一项逐一验证。恰满且完整可通过，其余异常拒绝。对不完整样本不得推断实际增减。原始值先在内存比较，仅向断言交具名布尔、枚举或计数。 |
| T07g AC-01、AC-02 · `PipeValidation.ColdStartThreads` | 三个独立窗口各采三点，分别验证 A 全程驻留、冷点后增加 B、先让 B 就绪再退出 A。核对受控就绪和归并数量依次为 1/1、2/2、2/2。稳定例原判定及成员均通过，允许一次。净增例首段增加 1、减少 0，此新编号第三点仍可见。替换例首段增加和减少各 1，总量及原判定可通过而成员核对必须拒绝。两项拒绝例次段成员不变、准入次数零。核对变化确实分别来自 B 和 A，不能只比较数量或把其他新增归入夹具。所有窗口仅快照受观测，IPC 调用零次。 |
| T07g AC-02、AC-03 · 输出和退出 | 在上述反例用同一摘要生成路径输出受控检查结果，逐项核对位置、阶段、完整性、线程比较、增减、留存和准入。对照失败样本先得到原判定再验证拒绝，不吞测试框架失败。核实正式 C 拒绝分支仍以致命失败返回且无真实命名调用。原受限失败入口仍退出 1。两条输出流无原始编号、句柄、地址、路径、标记或系统文本。 |
| T07g AC-03 · `PipeValidation.LocalWindowsPairs` 及独立对照 | 真实 C 仍有 15 点和 150 条记录，每轮两个终点各有 18/18 会话线程退出，全部 10 类均配对、零在用、零错误。快照累计 14、15。两段实测增量与本机独立随机对照相同，真实 C 三个起点满足原判据。核对空白三点、无 IPC 随机五点、连续轮次、两终点和所有原始等式。首轮失败不能被后轮覆盖。 |

### 有界验证与判定

每次受审版本只安排一套正式矩阵。按[最终 T07](#t07f4-与最终-t07-独立验收)在全新 `t02b-t07g-` 目录做 Debug 和 Release 的配置、构建、逐名发现及 A–C，另在每配置构建后令 `$caseFilter = '^core\.PipeValidation\.(ColdStartReplay|ColdStartThreads)$'`，用 `ctest --test-dir $build -C $mode -N -R $caseFilter` 和 `ctest --test-dir $build -C $mode -R $caseFilter -V --output-on-failure --no-tests=error`，各发现并运行两项。干净基准原 129 项中含 20 项 IPC，新增后应为 131 和 22。沿用原分片、参数冲突、三个专用入口、故意失败、两个输出流和发布清单检查。每配置各三个新进程 C、一次同进程三轮及三次独立随机对照。所有其他筛选或全量运行中的 C 也需保留结果。不得跳过、重跑挑选、等待至稳定、补点或调节机器负载以求通过。

如有新的非受控异常，保留首次结果，停止交付。仅对出错配置另开一组定向观察，最多各一次同条件空白、无 IPC 随机对照、受影响入口。已有同轮证据足够则省略重复项。仅用受控的本地调试环境观察本次自行启动的隔离测试程序，单列观察开销。核对同一次运行中的受限成员变化、创建和退出，检查对应样点工具归还、测试线程归并及真实放行。没有可用符号、工具或同轮证据时当项记缺证。不得无限等待历史波动再次出现。观察轮不能替换正式运行。

| 证据 | 独立验收决策 |
| --- | --- |
| 反例未区分、共同判定错误、任一原标准退化，或新异常已查明责任路径 | `CHANGES_REQUIRED`。退回对应步骤。超出本项的故障先独立补需求、方案、任务。复验须在对应触发条件上有修复前后证据，原全部判据仍须通过。 |
| 新出现未解释的差额、未核实归还、缺必需证据或版本不匹配 | `BLOCKED`。列出具体缺项和下一项有区分力的证据。禁止以额外成功轮次替代。 |
| 历史现象没有再次发生，首败及全部摘要已保留，首次拒绝能用原始三点独立回放，真实线程三种控制均由所属证据准确区分，原失败分支未进入 IPC 的代码与逐类记录一致，新受审版本全部检查通过 | 只可对 T07g 记 `PASS`，注明“观测缺口已补，历史净增来源未明，准许新版本重新验收”。正面依据是可复核地重建拒绝、独立检出真实进入和替换、证明边界未放行及新测量完整。历史失败仍无回收结论，不声称原差异已消失。无须以已退出进程的身份重建作为新版本验收前置。 |

**R1 正式重验。** 原版本和首败记录永远保留。未涉及的六份候选文件按 R1 实施清单核对。共享的 `windows_pipe_tests.cpp` 从已验 T07g 起仅合入原 R1 视图保留和检查增量，同时核对两份父版本差异。冲突或其他改动先回到相应实施及审查。合版核实原查询 AC 及新观测均保留。依 R1-03、R1-04 用全新目录在两个配置分别验证原专项四项、新两项、全部 IPC、原 A–C 和全部测试。仅有上列变更时全量应为 134 项、IPC 25 项，另有已验增量则据实逐名对账。逐轮新证据独立满足要求且无新未决失败，才可对该版本记 R1-04 通过。新失败继续执行上述分支，不以 T07g 或旧 R1 的通过项抵扣。

| 项目 | 受审版本、人员与证据 | 结论 |
| --- | --- | --- |
| T07g1 方案审查 | 待记录 | 待审 |
| T07g2 实施及 T07g3 代码审查 | 待记录 | 待实施 |
| T07g4 独立验证 | AC-01、AC-02、AC-03 各自命令、退出、证据与复验资格待记录 | 待验证 |
| T07g5 重新验收 | 独立合版摘要及新 R1-03、R1-04 待记录 | 原 R1-04 仍为 `BLOCKED` |
