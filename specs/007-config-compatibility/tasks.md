# 007 · 旧配置兼容任务与验收记录

对应[需求](spec.md)、[方案](plan.md)及 [002 T03a](../002-client-architecture/tasks.md)。本页任务编号只在 007 内使用。第一阶段为配置兼容库及合成数据验证。T07 主工作区代码复核和 T08 独立验收均通过。后续接线、第二阶段故障验证和第三阶段语音验收见 C1–C4。T08 后发现的实体键分配缺陷另按 F01–F06 交付和验收。

## 第一阶段 · 实施顺序

遵循 [002 的独立审查顺序](../002-client-architecture/plan.md)。主代理只调度和管理。原始设计和独立方案审查分别由两位不同的 `gpt-6.3-astra xhigh` 承担。实施、全新独立代码审查、审查通过后的独立验证分别由三位不同的 `gpt-6.2-sol xhigh` 承担。全部使用默认速度，禁用 1.5 倍速。设计者、实施者不得自批。

各项依次列 AC、直接前置、修改范围、交付、验证方法和完成条件。路径相对 `apps/windows/motedeck-cpp/`。T02–T06 为同一配置模块及配套测试的交付步骤。T02–T04 只核对 B 中已交付的解析、投影和内部选择处理，完整 `prepare` 及端到端候选断言留给 T05、T06。独立执行 A、B 及验收结论在 T07 通过后的 T08 记录。其他独立功能、模块、修复及构建变更分别先完成规格、方案、任务与独立审查。

- [x] T01 · AC-01 至 AC-09 · 前置为 007 三份文档齐备及 [004 的目标契约](../004-build-skeleton/plan.md)可查。独立检查 001、002、004 约束和旧版依据，复核格式、字段、错误、分期、任务依赖及 B 的期望。只在本清单记录当前版本、结论和问题。方案 `PASS` 且 [004 T07](../004-build-skeleton/tasks.md) 已独立验证通过后才能实施。
- [x] T02 · AC-01、AC-02、AC-08、AC-09 · 依赖 T01。修改 `src/CMakeLists.txt`、`tests/CMakeLists.txt`，在 `src/config/` 与 `tests/config/` 交付库、测试目标、三槽值类型、无损解析与身份接口、独立合成夹具。按 A、B1、B2、B8 核对编译依赖、字节序、键表和非法输入分支。新增目标有真实源与测试，保持 004 原组无反向依赖。
- [x] T03 · AC-01、AC-02、AC-03、AC-04、AC-08 · 依赖 T02。交付设置、选择和逐设备记录的解析、桌面默认、投影与内部选择变换。在上述两个目录按 B1–B4、B8 核对无主、其他型号、混合格式、选择撤销和只读预览。原始所有者与对外选择分离，选择不会覆盖或驱逐旧记录。
- [x] T04 · AC-04、AC-05、AC-06、AC-08 · 依赖 T03。交付映射视图、整组快捷键校验、损坏隔离、语音占位、型号库及测试。在 `src/config/` 和 `tests/config/` 对照 B4–B6、B8 检查 14 键、四种快捷键上下文、手势保护、共享覆盖及版本。视图不含可执行对象，无跨库同步。
- [x] T05 · AC-03 至 AC-08 · 依赖 T03、T04。完成同目录的 `ChangeSet`、`prepare`、受影响槽比较、候选重解码与整批拒绝测试。按 B3–B8 逐例核对结果、未修改子树、失败时输入及旧快照不变。提交成功语义留给 T03b，任何失败不得输出部分候选。
- [x] T06 · AC-01 至 AC-09 · 依赖 T02–T05。补齐 `tests/config/` 的隔离目录往返、独立期待值、隐私断言与清单登记。按 A、B 检查原测试仍在、用例都有具体断言，逐项列明变更和未验证项。交付完整待审文件版本，无真实配置、源外依赖、入口或旧客户端改动。
- [x] R01 · AC-03 至 AC-08 · 依赖初版 T07 问题清单和修订的三份正文。由独立方案审查者对照 v0.4.9 和原批准范围，在本清单记录第三轮正文摘要、差异和结论。核对存量转换、新写入、预览、选择、候选及成对验收覆盖，方案 `PASS` 才可启动 R02。
- [x] R02 · AC-01 至 AC-08 · 依赖 R01。实施者先在 `tests/config/` 固定下方 B 补充用例、完整对照及错误断言，再在 `src/config/` 修正解码、投影、移除和原基准核对，按需仅在原两处 CMake 目标清单登记新文件。逐项按 B1–B8 核对正反例、失败无候选及重试。所有初审问题都有对应修改与可复现断言，原通过路径仍保留。
- [x] R03 · AC-01 至 AC-09 · 依赖 R02。实施者核对 `src/config/`、`tests/config/` 和目标清单，按 A、B 静态核对测试名、覆盖、依赖和隐私，在本页另附修订版本全量交付清单、处置、自查结果与未验证项，不改写初版清单。确认正式待审树的两份共享清单及全部文件与交审摘要一致后交 T07 复审。
- [x] R04 · AC-01、AC-03 至 AC-09 · 依赖 T07 二审意见和第四轮三份正文。独立方案审查者对照旧版、UCD 15.0.0 来源和下方验收反例，核对保留范围、顺序、回退、容量归属及许可体积。在本页记录受审摘要与结论，方案 `PASS` 才可实施。
- [x] R05 · AC-01、AC-04 至 AC-06、AC-08、AC-09 · 依赖 R04。先在 `tests/config/` 增补字符用例，再在 `src/config/` 实现私有字符表及第 2 节分字段比较。按第 7 节核对官方文件摘要，独立比对提取后每项的来源、覆盖和输出，记录条数、差异数。登记仓库根 `THIRD_PARTY_NOTICES.md` 与 `THIRD_PARTY_LICENSES/Unicode-15.0.0/LICENSE.txt`，核对原许可、来源和分发说明。仅按需在原两处 CMake 目标清单列入本项文件。B1、B4–B6、B8 正反例齐备、数据无差异、无新增库或运行文件读取。
- [x] R06 · AC-03 至 AC-08 · 依赖 R04 和 R05 的字段解释。在 `tests/config/` 固定二审其余反例，再于 `src/config/` 修正成员顺序校验、等值模式保留、下溢判真和预览错误归属。按 B3–B8 核对正常结果与拒绝原因、无部分候选或预览、原基准可重用。原先通过的普通编辑、归属与语音保护断言均保留。
- [x] R07 · AC-01 至 AC-09 · 依赖 R05、R06。实施者按 A、B 复核上述实现、用例、目标和两份许可材料，核对根目录说明不覆盖他人改动。另附交审树完整摘要、二审逐项处置、自查和未验证项，保留旧证据。方案文档与实现分开交付。全部变更可据清单复核后进入 T07。
- [x] T07 · AC-01 至 AC-09 · 初审依赖 T06，二审依赖 R03，本轮复审依赖 R07。全新 Sol 审查本项全部实现、测试、CMake 和依赖差异，在本页记录问题、处理及版本。按 B 逐项追踪原件到候选，复核手势归属、保护字段、容量与恢复、异常无泄露。检查 C3 中属于本库的容量和归属保护已实现，不要求后续事务或动作模块存在。当前代码版本 `PASS` 才启动 T08。
- [x] T08 · AC-01 至 AC-09 · 依赖 T07 当前版本 `PASS`。第三位 Sol 复核同一代码版本，在独立构建目录执行 A、B。按下方每条 AC 记录实际配置、命令、结果与证据。两个配置均发现预期用例且全部通过、无缺失项后，向 002 T03a 交付第一阶段结果。其他模块的接线与第二阶段验证保留各自状态。

## A · 双配置独立验证

实际结果见本页主工作区验收记录。从仓库根目录沿用 [004 清单 A](../004-build-skeleton/tasks.md) 的 PowerShell 环境准备、Git 状态检查、Qt 路径与 `$options` 定义，包括可选的同版本本地 GoogleTest 归档。用下列新目录代替 004 的配置命令，不复用其他任务的构建树。记录实际工具版本、平台及基准，不保留机器私有路径。

```powershell
$build = Join-Path '.build' ('t03a-' + [guid]::NewGuid().ToString('N'))
cmake -B $build @options
if ($LASTEXITCODE -ne 0) { throw '配置失败' }
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel --verbose
    if ($LASTEXITCODE -ne 0) { throw "$mode 构建失败" }
    foreach ($file in "lib/$mode/motedeck_config.lib", "tests/$mode/motedeck_config_tests.exe") {
        $item = Get-Item -LiteralPath (Join-Path $build $file) -ErrorAction Stop
        if ($item.Length -le 0) { throw "空产物 $file" }
        $item | Select-Object Name, Length
    }
    ctest --test-dir $build -C $mode -N
    if ($LASTEXITCODE -ne 0) { throw "$mode 发现失败" }
    foreach ($group in 'config', 'core', 'buttons', 'ui') {
        ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$mode $group 失败" }
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw "$mode 全量测试失败" }
}
git diff --check
if ($LASTEXITCODE -ne 0) { throw '变更格式检查失败' }
git status --short --branch
```

1. 按 `config.` 前缀比对 B 各测试名及实际参数组数。任一预期项缺失、跳过、超时、未发现或无断言都不能通过。全量覆盖当前树其余测试组。查看两种配置下的链接命令和目标图，确认新增依赖仅在本库和测试目标，原 core、buttons 及其独立测试无 Qt 依赖。
2. 取紧邻本项接入前、同架构工具链和语言的可复核 Release 产物清单。比较四程序的文件名、长度、导入 DLL 和新增文件，单列 `motedeck_config.lib` 与测试程序大小。库未接入入口时不能把静态库字节当成发布增量。缺可比基线时记录缺口并补取同一前置版本，不能填估算值。T03b 再测接线后变化。
3. 复核英文源码、具名函数、无窗口或语音运行依赖、没有生产目录读写及测试泄露。只保留脱敏结果和计数。测试文件与临时目录用夹具生命周期管理，独立验收后检查本项变更清单与受审版本一致。
4. 按方案第 7 节复查 UCD 版本、提取记录、许可文本摘要与第三方说明。核对构建与测试无需联网取得字符表，不新增 Python、ICU 或数据文件运行依赖。除原有 Release 比较，单列新许可文本字节、说明变动字节、表的实际存储和静态库大小。随包说明与许可的检查可对照[原发布测试](../../apps/windows/motedeck/tests/test_open_source_release.py)，不改旧版打包或发布逻辑。

## B · 第一阶段合成样本和预期

以下为拟用 GoogleTest 名称。用手工构造的 UTF-8 文档、静态期望值和独立的测试读回检查，不调用生产编码器生成基准。通过 `QTemporaryDir` 建立唯一根，只允许测试夹具写入三份合成源和另一个候选副本目录。每轮分别检查源文件存在性和原字节，未涉及槽逐字节不变，目标字段逐个核对类型和值。普通值用独立 JSON 读回对照预期树，超精度数字与 BOM 另核对原字节。无用户样本、真实设备或旧客户端进程。

**往返断言。** 以每一步调用前的输入副本和手工指定的期望变更构成独立预期。比较实际槽集、顺序及完整候选树，检查字段存在性、类型、数组顺序、非目标数据和迁移归属。另对旧数值词法、原样保留段和键顺序做字节检查。逐项核对 `expectedView` 与独立预期及再次解码的结果，覆盖选择及可用行次序、桌面值和来源、映射状态与动作参数、备注、型号库标记、行和继承。只把实际候选写入临时目录读回，或只比较对象数量，均不足以证明合并正确。错误例逐一检查槽、阶段、原因、无部分候选及原件不动，含多项错误时检查顺序和数量。

| 组与拟用测试 | 输入、操作与通过条件 |
| --- | --- |
| B1 · `LegacyDocuments.MissingAndPresent`、`LegacyDocuments.LosslessRoundTrip` | 三槽逐一缺失、全缺失、前两槽空对象、无版本及 1、16、18 版，含 UTF-8 BOM、转义、非 ASCII 文本、空数组、空值与扩展整数 `9007199254740993`。检查未选择状态、桌面及空库默认、无编辑无候选。仅改关闭方式后重解码，必要时新建设置槽，其他缺失槽、扩展字段、数字精度均不变。空文件与读错见 B8。 |
| B2 · `EntityKey.LegacyVectors`、`EntityKey.ExplicitProfile` | 对下表合成 UUID 逐个核对大小写、成对括号、去连字符、不同容器及错误分隔、整数 0、1。拒绝大写已存键、63/65 位键。空档案、两个设备名、其他型号不能作为活动档案。旧模拟行与其他型号保持原数据但均不产生可用选择。 |
| B3 · `RemoteRecords.SelectSwitchReadd`、`RemoteRecords.UnassignedAndOtherModels` | 以扁平且属于 A、扁平且无主、扁平且属于其他型号 X、仅设置或仅绑定已迁移为起点。仅为原主或无主区预置一份端点与备注。执行选择 A → B → A → 移除 A → 重加 A，每轮重解码，重复选 A 可为无变化。检查有主旧值只回到原主，无主旧值隔离，新实体无端点。移除活动项后未选择，X 及未登记记录保留。另从无绑定文件的活动实体起步移除该实体，绑定仍缺失。 |
| B3 · `RemoteRecords.ExistingEndpoints` | 仅在已迁移夹具中预置 A、B 不同的端点与确认键备注，切换、修改普通备注、移除并重加。用候选字节及原槽独立核对各端点、旧实体记录、唯一活动指针和无顶层逐设备副本。整个 B3 不调用端点编辑接口。 |
| B4 · `MappingView.ChromecastDefaults`、`MappingView.EditOneGesture` | 逐项列出方案第 4 节 14 项期待值，检查部分覆盖、默认来源、显式禁用及缺失次级。旧开关整数 1、未知关闭方式及 `quit` 正确投影。对确认键单击、双击、长按和备注分别变更、清除。混入组合、物理签名、非默认注入模式、旧快捷键、聚焦点、复合动作、`open_remote_mic` 与 `openmexia_device`，核对未改字段、YT/NF 和信源备注保留。单个无效实体动作不变成默认或全局。 |
| B4 · `MappingView.DamagedCells`、`MappingView.LegacyChord` | 实体 `secondary_bindings.ok=null`、`display_notes.ok=3`、单条备注为数组、长按损坏、双击有效、未知触发器分别造样。检查受影响的动作或备注为 `Stored/Invalid`，尝试设置或清除均 `Merge/ProtectedField`，改另一个有效格可往返，未知子项不随最后一个已知子项删除。旧实体 `a+b`、单个 `ctrl` 等不符合整组规则的列表保持原序且标记 `legacyOnly`，修改相邻格仍保留。 |
| B5 · `ProfileLibrary.VersionsAndScope`、`ProfileLibrary.SharedSparseMapping` | 每版各放一份完整全局副本和稀疏应用行，分别取 `automatic` 和合法行 ID。只读时原版本不改。对同一应用的单击缺项、显式禁用长按和单独双击备注，直接核对两层来源与状态。仅改一格，版本 4、5 候选按方案补齐为 6，其他字段保留。切换 A、B 不产生应用库候选，两者使用同一覆盖和不同全局。不得新增物理或组合字段。 |
| B5 · `ProfileLibrary.ChordContexts`、`ProfileLibrary.DisableAndClear` | 按下方快捷键表逐项验证应用主、次映射和独立切换热键。旧复合步骤内 `keys=["a","b"]` 与结构合法的旧 `focus_keys` 原样读回。全局有有效长按时，输入 `SetAction(disabled)` 后该应用长按显式禁用，随后 `ClearAction` 才移除覆盖。全局相同的另一项既有覆盖保持实存。T04e 的编辑转换另在 C2 验证。 |
| B6 · `VoiceDeferred.ProtectedRoundTrip`、`VoiceDeferred.MixedGestures` | 同时构造顶层语音表、逐设备端点和热键、未分配区、旧模式及应用库中乱序 ID、关闭项、插件和可选字段。覆盖 `mic` 普通动作，实体旧 `voice`、`voice_toggle`、`voice_hold`、槽 2 和 99、模式切换、应用单击语音与同键普通长按。改长按、桌面、切换、重解码，逐层核对语音原值、顺序和归属。试改或删受保护格及其备注、向复合动作加语音步骤，均整批拒绝。 |
| B6 · `VoiceDeferred.InheritedAndStored` | A 单击 `voice_hold_2` 带错误 `keys` 仍是 `VoiceReserved`，B 同键普通。应用单击缺项时 A 继承占位，B 继承普通。仅给应用加备注不解除占位。分别新增普通和禁用覆盖，清除后 A 恢复占位，B 恢复普通，备注独立，实体原件不改。另测应用中实存单击语音、双击 `voice_mode_cycle` 均锁定，改这两格或其备注为 `Merge/ProtectedField`，普通长按可单独编辑。 |
| B7 · `ConfigChanges.ExactFileSet`、`ConfigChanges.RejectStaleOrInvalid` | 分别改一个桌面字段、一条实体映射、一条应用备注及同批三项，核对 1、1、1、3 份候选和槽名、顺序。相同值及清除缺项不生成候选。A 切 B 后以 B 的新快照提交 A 编辑，另测错误档案、重复目标、未知 UUID、无选择改键和最后一项无效。全部零候选，原件及快照不变。取正确实体后重试成功。 |
| B7 · `ConfigChanges.StoredEquality`、`ConfigChanges.ChordValidation` | 同一动作仅对象成员顺序或转义不同不产生候选。将缺失单击显式设为相同默认动作应生成候选。保留未知和非默认 `inject_mode` 时等值操作不重写，更换动作仍保留后端，明确改为默认才移除旧后端。相同目标重复两次拒绝，同一手势同时改普通动作和备注允许。用下表检查实体和应用 `SetAction`，失败时整批零候选。 |
| B7 · `ConfigChanges.RecordCapacity` | 仅登记当前 A，绑定记录已有 A 及 127 个未登记键，均不等于新键 B，设置记录尚有空间。选择 B 需要第 129 条绑定记录，期望 `Bindings/Merge/Capacity`，无任一候选，A、原文件及旧快照不变。复用该快照合法修改 A 的已有备注并重解码成功。 |
| B8 · `ConfigProtection.InvalidDocuments`、`ConfigProtection.ReadOnlyPreview`、`ConfigProtection.NoSensitiveDiagnostics` | 分槽注入读错、空文件、非法 UTF-8、截断、重名转义键、非对象根、布尔版本及未来版本。再测悬空活动键、重复行、129 行、非法字段、错误录音时间、伪运行键、重复应用进程、无效标记、缺全局主键、异常动作及应用库已淘汰语音种类。放入混合大小写和数组嵌套的禁存键。逐项核对阶段与原因码、无可提交快照、无候选、可用预览及修复后重载成功。检查错误与输出无敏感信息。 |
| B8 · `ConfigProtection.StrictVsLocal` | 对照 B4，实体次级容器根为数组时整槽失败，键下坏父容器只隔离本键，未知手势保留。应用库中坏父容器、未知手势、坏备注、次级 `voice_hold`、坏语音参数、非法顶层快捷键或切换热键均为 `Validate/InvalidDocument`。输入 `TooLarge` 得 `Read/Capacity`，输入 `ReadError` 得 `Read/ReadFailed`。全部 B7、B8 以方案第 6 节错误表逐项检查槽名、阶段、原因。 |

### 初版 T07 后补充的第一阶段断言

下列断言与上表一并验收。可在已有测试中按独立的场景编号补全，提交时记录实际测试名及样本数。成对输入每次只改变一个决定性字段。旧动作对照 [test_key_mapping.py](../../apps/windows/motedeck/tests/test_key_mapping.py) 中滚轮、关闭模式和聚焦点，语音槽对照 [test_app_profiles.py](../../apps/windows/motedeck/tests/test_app_profiles.py) 中有效槽与退役动作。旧版容错输入按方案第 4、5 节逐项构造。

| 组与拟用测试 | 合成起点、操作与独立期望 |
| --- | --- |
| B1 · `LegacyDocuments.LosslessRoundTrip` | 设置、绑定、型号库分别以带一个 BOM 和不带 BOM 的有效文档起步。已选 A 时单独改桌面、实体备注、应用备注，各自生成目标槽候选。逐槽检查自身 BOM 保持、无第二个 BOM、内容可读、旁路两槽与三份原件字节不变。新建设置、绑定文件均无 BOM。 |
| B3 · `RemoteRecords.SelectSwitchReadd`、`RemoteRecords.RemoveInactive` | 单列 A 为原主且设置与绑定均扁平、均无 `remote_settings` 的完整切换链。核对首次切 B 时两槽分别迁移至 A，B 的新行必须确实存在且为空，切回后取回原端点和备注。另登记 A、B 和其他型号 X，分别令 A、X、空串为原活动指针。放入旧 `selected_device_profile`、端点、备注，移除 B。只有设置候选，除版本和 B 登记外与旧树一致。另以两槽均有 B 记录且 B 未活动的夹具核对移除不删数据、重加能取回旧值。 |
| B4、B5 · `MappingView.LegacyActionValues`、`ProfileLibrary.LegacyActionValues` | 两层分别放入 `return` 携空白 URI、有目标且关闭模式 `null`、启动带旧关闭字段、聚焦模式 `null`、点位 `["0.25","1.5"]` 和 `[false,"-1e-1"]`、空数组回退模式、旧复合中的上下滚轮。核对有效模式、专有字段省略、坐标依次为 0.25/1 和 0/0、滚轮原种类与步骤顺序。修改相邻备注，独立读回原字段类型、拼写、顺序与值。对照非空或 `null` URI、丢失指定目标、全空白模式、非法坐标和带键滚轮步骤，逐个断言实体实存 `Invalid` 且禁止替换，应用为 `Profiles/Validate/InvalidDocument`。 |
| B5 · `ProfileLibrary.ProfileText` | 进程 `"\tsample.exe\n"` 可读并显示 `sample.exe`，改备注后原文仍在。进程内部换行、仅空白的应用进程、名称两端制表符、去空白后与另一行仅大小写不同的进程均拒绝整库。每个版本分别以 `automatic` 和已存 UUID 作为标记，逐一核对各行原值及仅允许的版本补项。 |
| B6 · `VoiceDeferred.LegacySlotValues` | 在有效 6 版行中用 `id="2"`、`gain_steps="1"`、`gain_auto=null`，另覆盖带符号增益、超范围增益、编号小数截断、非字符串徽章和 TSF、旧可选标记为 0。普通编辑后逐项核对语音树完全一致，包括空值、附加字段缺省及顺序。分别改为 `"2.0"` 编号、编号 0/100、`"02"` 和 2 同表、`gain_steps=null`、`enabled=1`、非文本插件模式、缺必填及未知字段，期望 `Profiles/Validate/InvalidDocument`。 |
| B6 · `VoiceDeferred.DecimalSlots` | 实体单击 `voice_hold_２` 参数合法与损坏两种样本均锁定，应用有效主映射 `voice_hold_２`、`voice_hold_０２` 同样锁定。动作、备注的设置及清除各拒绝，普通相邻手势可改，原文不动。对照 `voice_hold_1`、`voice_hold_100`、带符号或非数字后缀为实体 `Invalid`，应用整库拒绝。应用次级数字槽拒绝，模式切换仍受保护。 |
| B6 · `VoiceDeferred.MixedGestures` | 同批先改合法桌面字段和普通长按，再尝试删除实体语音格备注或替换应用实存语音动作。分别断言 `Bindings` 或 `Profiles` 的 `Merge/ProtectedField`，零候选，三槽及旧快照均未变。仅去掉保护项，用同一快照重试，合法两项生效，受保护格、备注及其他归属不变。 |
| B7 · `ConfigChanges.ExactFileSet` | 三个单槽样本分别核对桌面字段实存布尔值及来源、目标实体双击的动作种类及来源、指定 UUID 的长按备注文本及来源。逐个独立核对目标树、`expectedView`、读回视图与其余两槽原字节，再核对三项合批。重复请求的 `NoChange` 不能取代目标值断言。 |
| B7 · `ConfigChanges.StrictNewAction` | 实体和应用的新值分别验证合法坐标、模式、翻页组合及步骤后端。依次提交非 Quicker 空白 URI、启动带关闭模式、非法数字词法、越界坐标、旧滚轮编码、顶层动作内含后端或非法显式后端。每批混入一条合法修改，期望目标槽 `Merge/InvalidChange` 和零候选。用同一快照按 `SetAction.injectMode` 明确变更为合法后端后成功。 |
| B7 · `ConfigChanges.VerifyAgainstOriginal` | 使用与 `prepare` 同一路径的内部只读核对函数，给定原快照、从请求固定的预期和手工造出的可解码结果。分别漏改目标、误改同键备注、删除非活动语音字段、交换归属、改应用行顺序或未改数字词法。即使编码前后树相同也须检出，按违规槽 `Verify/VerificationFailed`，无候选，正确结果通过。同一原快照再交合法请求成功。不开放生产故障注入接口。 |
| B8 · `ConfigProtection.PreviewLayers` | 绑定非活动行坏、活动行有效、型号库有效。实体、全局副本及应用行各放语音动作和备注、模式切换、普通相邻动作。检查预览三层隐藏受保护格及备注，不补默认、不从实体回落，保留合法普通项。另测旧专用组合、坏备注、记录表壳损坏、选择损坏、坏库、含禁存键槽均按方案过滤。修复后重新解码，原语音格恢复 `VoiceReserved`，从未暴露语音参数。 |
| B8 · `ConfigProtection.NestedVersions` | 分别给 `remote_selection` 及两槽 `remote_settings` 缺失 `schema`、布尔值、字符串 `"1"`、整数 2，其他内容正确。前三者为对应槽 `Validate/InvalidDocument`，末项为 `Validate/UnsupportedVersion`。选择表缺非版本字段仍为 `Validate/InvalidSelection`，悬空引用为 `Project/InvalidSelection`。 |
| B8 · `ConfigProtection.InvalidDocuments`、`ConfigProtection.NoSensitiveDiagnostics` | 每个单错样本只允许一条错误，逐字段核对。多槽错误逐一核对有序列表的长度、槽、阶段和原因，不能只断言命中某一项。隐私样本在调用前独立保存三槽，失败后立即核对含禁存键的绑定原件及其他两槽的状态和字节。另取副本修复后重载，拒绝非法编辑后再次核对两组原件。相等性只输出布尔结果或差异计数。 |

### T07 二审后补充的第一阶段断言

沿用前两表的原件、精确错误、完整视图与往返核对。涉及成员顺序、数值词法和字符串内 U+FEFF 的样本采用手工 UTF-8 字节与独立预期，不经可能排序、舍入或去签名的工具重建样本。

| 组与拟用测试 | 合成起点、操作与独立期望 |
| --- | --- |
| B1、B5 · `ProfileLibrary.UnicodeIdentity` | 两行不同 UUID，单独令名称为 `Straße` 与 `STRASSE`，再单独令应用进程为 `straße.exe` 与 `strasse.exe`。均为 `Profiles/Validate/InvalidDocument`。另测 U+1C90 与 U+10D0 判重。名称 `Sample` 与 `\uFEFFSample`、应用进程 `sample.exe` 与 `\uFEFFsample.exe`、预组合和分解形式的 é 分别可共存。文件有无 BOM 两种情况下，改备注后原文与视图仍区分字符串内 U+FEFF。 |
| B4–B6 · `VoiceDeferred.SupplementaryDigits` | 槽后缀用 U+1E142 的 UTF-8 与 JSON 代理对 `\uD838\uDD42`，实体有效及附坏参数、应用有效单击均投影 `VoiceReserved`。改备注或清除动作均 `Merge/ProtectedField`，相邻普通编辑保留原文。旧语音编号与数字 2 碰撞时整库拒绝，单独用作编号、增益、旧聚焦点字符串中的十进制数字可读。上标 ² 不构成槽。 |
| B4、B5、B8 · `ConfigProtection.UnicodeContexts` | 禁存键 `addreß` 完整折叠后命中 `address`，含此键的数组扩展拒绝。持久化词元 `ſ`（U+017F）不可当作 `s`，旧实体组合标为 `legacyOnly`，旧应用顶层拒绝。对照 U+212A 作 `k` 的合法词元，原拼写保留。核对标量计长、两端空白与含 U+FEFF 的非空行。 |
| B4、B5 · `MappingView.LegacyFloatTruth` | 两个桌面开关、带目标的关闭模式、聚焦模式分别放 `1e-999`、`-1e-400`。期望关、`specified`、`auto`，包括 `launch_bridge_on_app_start` 和 `{"kind":"focus_input","focus_mode":1e-999}`。实体和应用均能读，邻项编辑不重写数字。对照 `0.5`、`5e-324` 和字符串 `"1e-999"` 为真，桌面开关为开，非法模式在实体格为 `Invalid`，在应用库为 `Validate/InvalidDocument`。 |
| B7 · `ConfigChanges.StoredEquality` | 实体与应用的 `return` 各配实存 `" WINUHID "`、`" SENDINPUT "`、混合大小写或转义字母模式。通过 `SetAction.injectMode` 明确指定相同合法小写模式。相同动作返回 `NoChange`，换动作则保留原后端字段的字节及相对位置。对照未知值明确改默认才删除，显式改为不同非默认时写新模式。 |
| B7 · `ConfigChanges.VerifyAgainstOriginal` | 原 `bindings.ok` 按顺序写为 `{"keys":["ctrl","a"],"kind":"key_combo","inject_mode":"winuhid"}`。请求只将 `a` 换为 `b`，正常候选须保持 `keys, kind, inject_mode`。在受损读回表中追加仅把 `kind` 移到 `keys` 前的合法 JSON，其他字段、值和字节不动。以同一原树和请求独立核对，必须为 `Bindings/Verify/VerificationFailed`，零候选。 |
| B3、B7 · `ConfigChanges.VerifyMemberOrder` | 逐例只交换仍可解码的成员。覆盖复合步骤对象、两项新增桌面字段、逆序请求的两个新按键、两种手势、选择或迁移后的记录。正确顺序可通过，仅顺序错误即按违规槽 `Verify/VerificationFailed`，零候选。另测等值编辑不受输入成员顺序影响，扁平迁移的原字段保持相对顺序。 |
| B8 · `ConfigProtection.PreviewCapacity` | 先以 `Profiles/Read/ReadFailed` 进入预览，设置和绑定有效且已选 A。在同一路径的内部替身中分别让选择复制、实体映射投影分配失败。错误列表第一项依次应为 `Settings/Project/Capacity` 或 `Bindings/Project/Capacity`，第二项仍为原读错。再以绑定读错、库有效进入预览，库投影分配失败时绑定原错在前，`Profiles/Project/Capacity` 在后。三例均无部分预览。另测本槽已有首错时保留首错。撤去替身可重新读取，完整故障注入仍归 C3。 |

**B4、B5、B7、B8 快捷键对照。** 下表用 `+` 表示按序词元列表，切换热键一列使用原字符串。映射分别覆盖单击、双击、长按。旧实体宽容读入的样本不作为新动作自动提交。逐组检查实体 `legacyOnly`、原词元及顺序，应用拒绝同时断言精确错误。仅比对配置数据，不触发系统快捷键。

| 词元 | 旧实体顶层 | 旧应用库顶层 | 新实体及应用顶层 | 切换热键 |
| --- | --- | --- | --- | --- |
| `ctrl+a`、`win`、`ralt`、`lctrl+win`、`ctrl+ctrl+a`、`vk_a2+win` | 保留 | 可读 | 允许 | 可读 |
| `a+b`、`ctrl+a+a`、`ctrl`、`ctrl+alt+delete`、`left_ctrl+ralt+vk_2e` | 保留，标记 `legacyOnly` | 拒绝整库 | 拒绝整批 | 可读 |
| `ctrl+vk_00`、`ctrl+numpad_left`、`unknown-key` | 保留，标记 `legacyOnly` | 拒绝整库 | 拒绝整批 | 拒绝整库 |

**B2 固定向量。** 取 [旧版容器算法](../../apps/windows/motedeck/src/motedeck/remote_selection.py)的前缀、单个零字节和下列合成容器的网络序字节，以 PowerShell 的 `Get-FileHash -InputStream` 计算 SHA-256 期望值。首行区分 GUID 混合字节序。三组均为合成数据，只作夹具，不能代替客户端验证。

| 用途 | 合成容器 | 预期键 |
| --- | --- | --- |
| 字节序 | `00112233-4455-6677-8899-aabbccddeeff` | `c45dd6a354d1df4361ddd7e54f457a18f0d00b5e71d56b281f3de7852496f0ce` |
| A | `11111111-1111-4111-8111-111111111111` | `5c9c4cb92e474060c466c423cc41f0c38d97ce4d391bcadcdd4f06e252887dad` |
| B | `22222222-2222-4222-8222-222222222222` | `7f08b04d0fae680a96c1392a3c95e652587516d72485b4b3c84ccb13ed7866d7` |

旧模拟项固定键为 `c3deaf3a900eb588360bffa1f485ca8d980bb7e84931615a2cbd3dc163767fce`。B8 的错误断言只输出测试编号、枚举和差异计数。夹具用独立合成标记模拟地址、路径、令牌、识别文本、键值和备注，捕获调用期间的标准输出、标准错误及 Qt 消息，检查标记和合成实体键命中数为零。禁止在参数名或失败断言中展开配置原文。

**旧版对照。** B1、B4、B6 对照 [test_config.py](../../apps/windows/motedeck/tests/test_config.py) 的桌面、隐私、动作和旧语音用例。B2 对照 [test_remote_selection.py](../../apps/windows/motedeck/tests/test_remote_selection.py) 的容器规范化与显式选择。B3、B7 对照 [test_remote_settings.py](../../apps/windows/motedeck/tests/test_remote_settings.py) 的无主、移除、旧视图和其他记录保护。B5、B6 对照 [test_app_profiles.py](../../apps/windows/motedeck/tests/test_app_profiles.py) 的 4 版升级、稀疏继承和显式禁用。快捷键表对照 [test_settings_ui_helpers.py](../../apps/windows/motedeck/tests/test_settings_ui_helpers.py) 的单独 Win、双普通键、重复键和系统安全组合。B8 对照 [test_settings_recovery.py](../../apps/windows/motedeck/tests/test_settings_recovery.py) 的只读预览和失败隔离。采用目标档案键表，保留本规格列出的新旧差异。旧版小米专属继承、读取升级写盘、清除退役语音字段等断言不直接搬用。

## C · 后续接线和分期

以下是交接检查，不作为 T03a 第一阶段通过的前置。各自另行完成对应规格、方案、任务、独立审查与独立验证，在所属清单记录结果。

- [ ] C1 · AC-01、AC-03 至 AC-09 · 依赖 T08 及 002 T02c。T03b 在 Service 和隔离文件夹中接入版本、事务、回读与 005 诊断，核对选择与映射保存后重启仅见完整版本、语音保留、失败只读和增量。实际命令及证据归 T03b，不直接向 [006](../006-local-ipc/plan.md) 现有短消息塞入快照。
- [ ] C2 · AC-02 至 AC-07 · 依赖 T08 和 [002](../002-client-architecture/tasks.md) 对应调用方的前置。T04d、T04e 离屏确认普通编辑和语音禁用。按方案第 6 节核对应用“未设置”覆盖有效全局长按、等于全局的编辑恢复稀疏、未编辑项不发操作，实体“未设置”清除次级。T05a、T05c 分别模拟及实测同名实体选择和切换，T08a、T08c 分别重放及实测继承、禁用和普通动作。T11 汇总真实用户路径，桌面、设备和后端分别留证，未执行均待实测。
- [ ] C3 · AC-01 至 AC-09 · 依赖 T08、C1、C2 的相关交付。第二阶段由 T14 扩展 `ConfigProtection.Limits`，分别检查深度 127/128/129、三槽容量上限前一字节/等于/后一字节、127/128/129 个记录、99/100/101 行应用库及跨边界候选。核对合法可读、超限零写入。用隔离 Service 逐步中断发布、回滚与外部改写，T16 核对普通和语音混合手势。问题先保留最小复现与 AC，再修订方案并按独立流程修复、复验 A、B 及相关正常路径。
- [ ] C4 · AC-06、AC-09 · 依赖第二阶段相关回归通过与语音专项交付。第三阶段 T09、T12 核对原语音设置和绑定的实际使用、迁移与输出端点。模拟和真实设备分列，实机待实测。完整发布体积归 [001 T08、T09](../001-client-conventions/tasks.md)。

## F · 实体键返回缺陷独立修复 · 第一阶段库级回归

原交付 `710c92a`，复现基准 `3329a94`。本修复依赖原 T08，不等待 012 实施或实机。沿用本页开头的五人分工、模型与速度，以及下节版本和结论规则。实施者只交付代码和测试，由新的独立代码审查者核对，审查通过后再由独立验证者执行构建、复现及回归。保留原交付证据，在文末追加本次记录。

- [x] F01 · AC-10 至 AC-13 · 前置为原 T08 和本次三份文档齐备。独立方案审查仅对照 007 接口、旧探针及栈、012 容量契约、构建约定和下表可达性，记录受审摘要及结论。明确排除调用者额外移动和 Qt DLL 覆盖推断。`PASS` 后才允许实施。
- [x] F02 · AC-10 至 AC-13 · 前置 F01 通过。只新增 `tests/config/entity_key_allocation_tests.cpp` 并在 `tests/CMakeLists.txt` 增加方案第 8 节的独立目标。交付下表四项及配套守卫。静态检查直接接收、注入窗口、匹配释放、退出码、作用域、隐私和发现规则，逐一对应预期后进入 F03。共享清单仅增本项目标，保留同期其他改动。
- [x] F03 · AC-10 至 AC-12 · 前置 F02。生产变更仅 `src/config/entity_key.cpp`。按方案第 8 节改两处返回构造并保留原校验和错误，逐段核对无隐式移动、悬空视图、公开头和调用方变化。交付三个文件的基准、相对路径、摘要与测试接入差异，静态自查完成后交审。
- [x] F04 · AC-10 至 AC-13 · 前置 F03。新的独立代码审查者只读复核受审三个文件、依赖、MSVC 异常路径和各项断言，对照身份向量、错误槽与原始反例，记录完整问题和版本。`PASS` 后才进入 F05，改动须重新交审。
- [x] F05 · AC-10 至 AC-13 · 前置 F04 通过且版本相同。在独立目录按下表与执行步骤验证旧基准和修复版，留存双配置原始退出码、命中计数、重试结果、发现列表、回归和 Release 对照，仅向本页追加脱敏结果。各 AC 分别有实际证据、全部必需检查通过且结论 `PASS` 才能验收。不用旧 T08 或 012 的结果代替。
- [x] F06 · AC-10 至 AC-13 · 前置 F05 通过。由获授权的交付者核对最终清单、受审摘要与暂存差异，007 这三份文档独立提交，F02–F03 的实现、测试和专用目标另作独立修复提交。不得夹带并行模块、探针和构建产物。共享文件按本项差异核对，若受审内容有变须回相应步骤。记录两次提交对应范围及验收依据，将已验证的修复版本交给 T05a 复跑 012 A7。本项交付以拆分和交接完成为准，调用方实测在所属清单记录。

### F 的独立复现与恢复矩阵

每个新测试的 CTest 完整名称为 `config.EntityKeyAllocation.` 加表内名称。使用 B2 的 A 行分组容器或其对应键，预期值来自固定表，不调用被测函数生成。所有成功、失败断言均在撤防后完成。成功要求完整 64 字节相等，失败逐项核对结果分支、无文件槽、阶段和原因。保留第一次成功结果及输入副本，失败后核对两者，再在同一进程无注入重试并核对精确键值。

| 名称 | AC | 复现与修复后的通过条件 |
| --- | --- | --- |
| `ParseOriginalPoint` | AC-10 至 AC-12 | 独立进程，解析入口仅在索引 2 注入。旧 Debug 终止，旧 Release 未命中且键正确。修复后实测命中则只返回 `Validate/Capacity`，未命中须证实分配总数不超过 2 且键正确。 |
| `ContainerOriginalPoint` | AC-10 至 AC-12 | 另一独立进程，容器入口仅在索引 0 注入。旧 Debug 终止，旧 Release 未命中且键正确。修复后同样按实测命中判定，未命中时分配总数须为 0。 |
| `SweepAndRecover` | AC-10 至 AC-13 | 修复版分别对两个入口先无故障计数，改变或释放本次输入后原结果仍正确。每个配置、每个入口需测到 `n ≥ 1`，防止替换失效而空跑。用独立的相同输入从零逐一注入到 `n−1`，每次恰好命中一次、只返回 `Validate/Capacity` 且可立即恢复。索引 `n` 须实测 `n` 次分配、零命中并成功。分别记录两配置两个入口的计数，不能照抄旧版索引。 |
| `InvalidInputs` | AC-10、AC-12、AC-13 | 首次分配待命，逐项传入截短、加长、大写的键及错误分隔、整数 0、1 的 UUID。零次分配、零命中，前者 `Validate/InvalidSelection`，后者 `Validate/InvalidContainer`。每项单独撤防并验证原输入、旧结果与有效重试。 |

### F05 执行步骤

1. 沿用 A 的环境和 VS 2022 x64 双配置，记录实际编译器、运行库、Qt、语言、输入版本和 SHA-256。准备两个隔离源目录与独立新构建目录。旧目录只在 `3329a94` 叠加 F04 通过的测试源和注册该目标的增量，校验 `entity_key.cpp` 仍为旧摘要。修复目录用完整受审版本。不得覆盖工作树或依赖本地临时探针。
2. 旧目录按 A 配置，每个 `$mode` 执行 `cmake --build $build --config $mode --target motedeck_config_entity_allocation_tests --parallel`。分别将 `$case` 设为表中前两个名称，运行 `& (Join-Path $build "tests/$mode/motedeck_config_entity_allocation_tests.exe") "--gtest_filter=EntityKeyAllocation.$case"`，逐次立即记录 `$LASTEXITCODE`、确实运行的测试名及输出。两次 Debug 各应执行到注入点并以 14 退出，两次 Release 各运行一项、零命中且通过，GoogleTest 退出 0。此处只复现原点，不要求旧版通过修复后扫描。CTest 汇总码不代替子进程退出码。
3. 修复目录执行 A 的双配置构建、发现、分组及全量回归。每种配置再执行 `ctest --test-dir $build -C $mode -R '^config[.]EntityKeyAllocation[.]' --verbose --no-tests=error` 和 `ctest --test-dir $build -C $mode -R '^config[.]EntityKey[.]' --output-on-failure --no-tests=error`。前者四项逐一运行，后者原 B2 两项，均须零失败、零跳过、无超时。逐项核对矩阵，输出不得带键、容器或配置原文。任一非预期退出或漏测均不得通过。
4. 单独创建空目录，沿用 A 的生成选项并把 `BUILD_TESTING` 的值替换为 `OFF`。配置、构建 Release 并查验生成目标和文件，确认没有新增测试程序或替换分配入口。对照修复前同一集成基线、同工具链和语言下的 Release 清单及导入库，按 A 第 2、3 项记录程序、静态库和新增测试体积与源码边界。原基准与实际交付前置若不同，须另取紧邻交付前的同条件产物作体积对照。无需真实设备、Qt DLL 故障注入或系统耗尽实验。

## 独立审查与验收记录

每轮记录角色、代理、日期、范围及版本。已提交内容记录提交号，工作树记录基准提交、本项全部相对路径（含新增文件）及对应 SHA-256。设计清单自身取此标题之前的 UTF-8 内容，将每行开头的任务勾选标记 `- [x] ` 或 `- [X] ` 还原为 `- [ ] ` 后计算。只打勾或在本节追加记录不改变受审版本，修改任务文字须复审。代码审查与独立验证必须对应同一代码及测试版本。结论仅用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。有修改回到受影响的最早步骤并复审，有阻塞写明影响与解除条件。待审、待实施、待验证、待实测仅表示进度。

两轮设计基准均为 `cd2a5d9`，范围仅 `specs/007-config-compatibility/`。首轮 SHA-256 如下。

| 文件 | 正文摘要 |
| --- | --- |
| `spec.md` | `CB8B2CF62E6D65DAD0AA10F4655EB6C28D150063EF6604040F6797E81D0B723D` |
| `plan.md` | `5A718392BC94F8E2783E19AC1B5F53B3BE8A9824F08E29BE0AB2E759ABF77D2D` |
| `tasks.md` | `79C597F8285AB5342B75F3B7906A1652C5BF2B3AB1A15348DC2F8C5118628A26` |

第二轮待复审版本的 SHA-256 如下。

| 文件 | 正文摘要 |
| --- | --- |
| `spec.md` | `E281086429633523E32FB2624BDDE3D33F42586367B06B6F44058513B9905AC7` |
| `plan.md` | `A0DAB1619BA7D5A1AD2DC2BE02138A71B70D67E26014573636609587329A2875` |
| `tasks.md` | `BB76A46539F4907020757D02192F9FF75FD0FF138B487EC4EC10912948FF02BE` |

| 环节 | 代理、日期、版本 | 结论或进度 | 问题、证据和复核 |
| --- | --- | --- | --- |
| 原始设计 | `t03a_design`，2026-12-27，首轮 | 已交审 | 三份规格文档及 AC 覆盖 |
| 独立方案审查 | `review_007`，2026-12-27，首轮 | `CHANGES_REQUIRED` | 旧快捷键整组校验、局部损坏与语音继承、编辑转换与等值、超限及错误阶段、测试可达性与版本管理 |
| 设计修订 | `t03a_design`，2026-12-27，第二轮 | 待复审 | 按下表逐项修订，尚待独立复核 |
| 独立方案复审 | `review_007`，2026-12-27，第二轮 | `PASS` | 三份正文摘要与上表一致，首轮五项均关闭。004 T07 已由 `verify_004` 独立验收通过（`d706b70` / `e2f511f`）。 |
| 实施 | `implement_007`，2026-12-27，基准 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498` | 已交审 | T02–T06 交付文件和实施自查见下节。 |
| 全新独立代码审查 | `code_review_007`，2026-12-27，隔离初版 `e2f511f` | `CHANGES_REQUIRED` | 受审范围与下方 T02–T06 清单全部 28 份摘要相符，详见初版 T07 处置。 |
| 设计修订 | `t03a_design`，2026-12-27，第三轮 | 待复审 | 只修订隔离副本三份文档，初版实施清单与证据保留。 |
| 独立方案复审 | `review_007`，2026-12-27，第三轮 | `PASS` | 三份正文摘要与第三轮表一致。R01 复核存量解释、新值校验、原基准核对、预览过滤与分期。 |
| 修订实施 | `implement_007`，2026-12-27，隔离副本基准 `e2f511f` | 已交复审 | R02 和 R03 自查完成，修订版本完整摘要及首审问题处置见下节。 |
| 独立代码复审 | `code_review_007`，2026-12-27，R02、R03 隔离交付 `e2f511f` | `CHANGES_REQUIRED` | 二审清单 30 份摘要一致，首轮六项已有修订。第二轮待改问题见下方第四轮交审记录。 |
| 设计修订 | `t03a_design`，2026-12-27，第四轮 | 待复审 | 仅修订隔离副本 007 三份文档，保留 R01、R02、R03 证据。 |
| 独立方案复审 | `review_007`，2026-12-27，第四轮 | `PASS` | R04 独立核对第四轮三份正文、UCD 来源和许可及五项成对反例。 |
| 修订实施 | `implement_007`，2026-12-27，隔离副本基准 `e2f511f` | 已交复审 | R05–R07 完成。完整版本、Unicode 数据复核及五项处置见下节。 |
| 独立代码复审 | `code_review_007`，隔离 R05–R07 交付 `e2f511f` | `CHANGES_REQUIRED` | 三审核对 33 份文件摘要及 45 个用例定义，二审五项已关闭。唯一阻断是 Quicker URI 的 Unicode 前缀边界。 |
| 三审后修订 | `implement_007`，隔离副本基准 `e2f511f` | 已交复审 | 按第四轮获批方案修正唯一阻断项。变更摘要与自查见下节。 |
| 独立代码复审 | `code_review_007`，四审隔离交付 `e2f511f` | `PASS` | 隔离交付 33 份摘要一致，Quicker URI Unicode 前缀问题关闭。该结论对应同步前的隔离交付。 |
| 另一位 Sol 独立验证 | `verify_007`，2026-12-27，四审通过的隔离交付 `e2f511f` | 隔离预验收 `PASS` | Debug、Release 各通过 46 项配置测试和 51 项全量测试。主工作区同步、独立代码复核及双配置回归待执行。 |

### 首轮意见处置

| 事项 | 本轮修改及复核入口 |
| --- | --- |
| 1. 快捷键兼容 | AC-04、AC-05，方案第 4 节区分实体存量、应用库、新动作、复合子项与切换热键，列出整组检查及模式切换动作。B4–B8 分别列出允许、拒绝和保留结果。 |
| 2. 损坏与语音保护 | AC-04、AC-06 至 AC-08，方案第 4 节规定坏容器、坏格和语音占位的优先级、锁定范围与分层覆盖。B4、B6、B8 核对受保护原值和独立手势。 |
| 3. 存储与编辑 | AC-04、AC-05、AC-07，方案第 6 节分离存储比较、模式保留和 T04e 的编辑转换。B5、B7 与 C2 分开核对。 |
| 4. 候选越限与错误 | AC-07、AC-08，方案第 2、6 节明确限长读取和错误矩阵。B7 增加第 129 条记录的候选拒绝与重试，B8 区分读取错误与超限，完整边界留 C3。 |
| 5. 夹具与流程 | AC-03 及 B3 分离旧扁平输入与预置端点。T02–T04 分段核对，不依赖 T05 的公共合并接口。版本排除勾选状态，实施仍须 004 独立验证。 |

### T02–T06 实施交审清单

隔离副本的基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。上表第二轮的三份获批正文摘要已重新核对。以下路径相对仓库根目录，摘要记录隔离副本内的交付字节。同步到主工作区时需核对两份共享 CMake 清单的合并内容，并为 T07 登记同步后的版本。

| 文件 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `694A467077D88CAEE2C0B919F98148C3AC4EA7E7F4E99CD403B3DAFF606F0D51` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `19DD98AF9D29034C3DA4FCA0D6C8508E19271CD2E3E363C2C8AA3EBC06292887` |
| `apps/windows/motedeck-cpp/src/config/actions.cpp` | `196FDDB001BE96969A5CBBDA004C7A55D6D63E47E272418BAA2D08A869E50C4C` |
| `apps/windows/motedeck-cpp/src/config/changes.cpp` | `35D488B58D578658C0BC3A5F7398343F47FBC6FA559D947A3558A437CD0D2542` |
| `apps/windows/motedeck-cpp/src/config/changes.h` | `414B8888017A4B762F8AA83D200EE588CDF5995D199EF123607E0C591BD07A32` |
| `apps/windows/motedeck-cpp/src/config/document_codec.cpp` | `D0C91E4BDF37F2EA8C75F3226E9BDBBBD1399089D5FA77E1AD8AB2229C44D977` |
| `apps/windows/motedeck-cpp/src/config/document_codec.h` | `1A7F59649003D43B768F7C113564AE24B9BDDD23168EED9C4C9C78FD3D28B417` |
| `apps/windows/motedeck-cpp/src/config/documents.h` | `4FB664EA27A54022183D8859B912C9C23C20E290FB2FBFCA0A8E4246AD862D39` |
| `apps/windows/motedeck-cpp/src/config/entity_key.cpp` | `0E5CAE22A477FE2D5AC55F59B007066F994E28E93985D27A7A4ACB001F60E815` |
| `apps/windows/motedeck-cpp/src/config/entity_key.h` | `8D8084A3415778D0C2058A99670B4F8DE2581855AD8C86D5D89ACE60047DA089` |
| `apps/windows/motedeck-cpp/src/config/mapping_internal.h` | `2325E45333104CC126414411FD76903A49D4CEF752E93731897FCF6DCB83436D` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.cpp` | `F7CFB61E253211B2E8AFFAB7DE8873AF60DB6344B48C7B74024173D359745F89` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.h` | `1BE60BA546CA8E201CEB809FE9D0A14E3EC91741CE5BEDDD9B6FE9F6D2948B65` |
| `apps/windows/motedeck-cpp/src/config/profile_library.cpp` | `2F6B4E2BD114131E3851246E9DB8663C8D2613CF25A40CAC442176ECD277EBAF` |
| `apps/windows/motedeck-cpp/src/config/remote_records.cpp` | `C0471B15D8E86F73E480CFD4E06340579196DCD0762001A31F8DD5744258FABC` |
| `apps/windows/motedeck-cpp/src/config/shortcuts.cpp` | `96F25ECDB5836412B16D67F3AB1DF78D0E25BA3384DE4CFF5F03B5EDA89694E6` |
| `apps/windows/motedeck-cpp/src/config/snapshot.cpp` | `596E44C3ED116605FD7A2761E7A81DB48931D61B57565DDB198D48DC390C3536` |
| `apps/windows/motedeck-cpp/src/config/snapshot.h` | `0DE6D61C22DF41BD3C10EB45DFAE800F4F8AC533F133C1D3DA7A63CC2AE605FC` |
| `apps/windows/motedeck-cpp/src/config/snapshot_internal.h` | `B20EAD872B026DE8574D81802F5ACAFBA2EAC034FAF602038D469E4FD754EBCF` |
| `apps/windows/motedeck-cpp/tests/config/changes_tests.cpp` | `19BE1169AD13DC2B8ECA865F602F7EC776711D7218EF70D3345576796B3D77BD` |
| `apps/windows/motedeck-cpp/tests/config/documents_tests.cpp` | `5FCE9A211DBD301277C3B3902D3C6EB3CFE0BB03781ABE849A2C27C1CE44C31F` |
| `apps/windows/motedeck-cpp/tests/config/fixture.cpp` | `CBBCF4C1BEFACC38E9D3D2C5FE3C4FF88F1D82FC2365DBD8BB8DB8A4553F5DA8` |
| `apps/windows/motedeck-cpp/tests/config/fixture.h` | `DE5134B756626FBC1C78E868067BADFFD54EDC018F9A3E60D3F1EEF3A6828B07` |
| `apps/windows/motedeck-cpp/tests/config/mapping_tests.cpp` | `904EE85F0AA45ECD749327A1E47E9D3A19B7698FD767C7C5592E220F13FCDF30` |
| `apps/windows/motedeck-cpp/tests/config/profiles_tests.cpp` | `8A5E4C398DDE2694830ED878D2C89BE8DADE88C943E7081E7121F723A185B54F` |
| `apps/windows/motedeck-cpp/tests/config/protection_tests.cpp` | `71F505C0F2FE4BE7F8964B4EC1729977368A4C90309E8927B01A958B3F829787` |
| `apps/windows/motedeck-cpp/tests/config/records_tests.cpp` | `EBE22F1E3E2108E749C302C21A7C4A11866C6E90DBBCC0267EF0935F18755530` |
| `apps/windows/motedeck-cpp/tests/config/voice_tests.cpp` | `5139774DF8E896EF87371BD4C139C55F7090DDC9507BC4A9B110FFBF7B55AE9F` |

在隔离副本使用 VS 2022 v143 与 Qt 5.13.2 头文件，以 `cl /Zs /std:c++17 /EHsc /utf-8 /W4` 对 17 个 C++ 实现和测试翻译单元作语法检查，退出码 0。静态核对两处目标文件引用、8 个测试组的 27 个用例定义、新增 26 个 C++ 文件格式及生产代码边界。独立计算 4 个合成摘要，解析检查 10 份手工构造的有效 JSON 夹具。隔离副本的 `git diff --check` 通过。

初版交付时 T07 待审。双配置 CMake 构建、CTest 发现与运行、链接依赖及 Release 产物比较由 T08 在当前版本独立代码审查通过后执行。C1–C4 使用各自的验收记录。

### 初版 T07 处置与第三轮设计交审

初版 T07 结论为 `CHANGES_REQUIRED`。下表仅记录设计修订和实施验收入口。初审实施问题仍需 R02、R03 逐条列明实际修复、测试和版本，T07 复审前不核销。不得将初版自查结果计为本轮验证。

| 问题 | 本次设计处置及后续核查 |
| --- | --- |
| 已存动作解释、滚轮步骤、进程检查时机 | AC-04、AC-05、AC-07，方案第 4、5、6 节。分开存量校验、视图和新写入，B4、B5、B7 核对可读与拒绝对照及原值往返。 |
| 语音表可选值和十进制槽号 | AC-06、AC-08，方案第 4、5 节。限定允许的旧转换和规范后查重，不改原数据。B6 核对语音动作与备注锁定、旧值往返及损坏整库拒绝。 |
| 候选缺少原基准对照 | AC-03 至 AC-08，方案第 6 节。合并前固定差异范围，读回后与原树及请求核对。B7 用可正常解码的错误结果逐项检查，B3–B6 检查合法归属变化。 |
| 只读预览中受保护格 | AC-06、AC-08，方案第 6 节。预览统一过滤实体、全局副本及应用行，禁止回落，B8 核对受保护格及备注不暴露、合法相邻项仍可见。 |
| 移除非活动项连带改动 | AC-03，方案第 3 节。按原始活动指针决定是否迁移及清除旧提示。B3 对照三种活动状态与重加。 |
| 初版测试覆盖及期望独立性 | AC-01 至 AC-09，A、B 及 R02、R03。已按完整首审第 6 项补充 B1 每槽 BOM、B3 双扁平有主、B6 保护项前有合法编辑及重试、B7 单槽目标值、B8 精确错误表及独立保存绑定原件。完整容量矩阵仍在 C3。 |

第三轮基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。范围为隔离副本下列三份正文，清单按本节开头的规则计算。设计者仅检查链接、格式、版本及交付清单摘要。隔离副本不含 005、006 的方案文件，这两处相对链接已在主工作区只读核对。初版 28 份交审文件复核一致。未运行构建或测试。

| 文件 | 第三轮待审正文 SHA-256 |
| --- | --- |
| `specs/007-config-compatibility/spec.md` | `35DCB6682AD71AD50F7B2920C5533ADC669246D3ACDC53BE9EF7E8F1B85DF9C8` |
| `specs/007-config-compatibility/plan.md` | `E4DF117D8AF26FF8E2DF5690E025C7FAC69B473567479315B3F715EAB9336A59` |
| `specs/007-config-compatibility/tasks.md` | `D93208A79D36CDF3EF365014396F359304BB8AA46298017EDF0C220E32F71806` |

### R02、R03 修订实施交审清单

隔离副本仍基于 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。本节版本为同步前交付，初版记录保留。同步后按同一范围重新核对受审字节，特别是两份共享 CMake 清单。

| 初审项 | 本轮实际修改与静态核对入口 |
| --- | --- |
| 1. 旧滚轮与语音槽 | 旧复合步骤允许存量滚轮，映射视图和原文保留滚轮种类。Unicode 十进制槽在普通校验前识别并锁定，包括损坏实存实体格。覆盖 `MappingView.LegacyActionValues`、`ProfileLibrary.LegacyActionValues`、`VoiceDeferred.DecimalSlots`。 |
| 2. 存量转换与新值边界 | 区分存量字段解释和新动作验证，保留原语音树，嵌套版本独立分类。覆盖 `ProfileLibrary.ProfileText`、`VoiceDeferred.LegacySlotValues`、`ConfigChanges.StrictNewAction`、`ConfigProtection.NestedVersions`。 |
| 3. 原基准核对 | 合并前固定槽、选择和字段差异。读回后独立对照原树和预期，包括旧子树原文、归属、BOM、版本及旁路状态。覆盖 `ConfigChanges.VerifyAgainstOriginal` 的合法读回及六种可解码偏差，共用夹具核对完整读回视图。 |
| 4. 只读预览 | 三层使用同一过滤规则，应用预览停用回落，绑定记录外壳与活动行分别检查。覆盖 `ConfigProtection.PreviewLayers` 和 `ReadOnlyPreview`。 |
| 5. 非活动移除 | 只删登记行，保留活动指针、派生字段及两槽记录。覆盖 `RemoteRecords.RemoveInactive`。 |
| 6. 原件与期望覆盖 | 新增逐槽 BOM、双扁平有主迁移、合法变更领先的保护拒绝和重试、单槽值、精确错误与失败原件检查。覆盖 `SlotBomRoundTrip`、`SelectSwitchReadd`、`MixedGestures`、`ExactFileSet`、`InvalidDocuments`、`NoSensitiveDiagnostics`。 |

| 文件 | 修订版 SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `EDB48168929122E016BC28F7501906DF205D0B41BBC3FEAFC93CF7CE39BE7455` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `19DD98AF9D29034C3DA4FCA0D6C8508E19271CD2E3E363C2C8AA3EBC06292887` |
| `apps/windows/motedeck-cpp/src/config/actions.cpp` | `54941F69660C687E61778E005EF5848AFA8A650C68405D610440578E971F2C37` |
| `apps/windows/motedeck-cpp/src/config/candidate_verification.cpp` | `79DF25F4FBB461E86196307701B5AE4BA8D1B3F2AC97A6A02CCA15693EF45FEE` |
| `apps/windows/motedeck-cpp/src/config/candidate_verification.h` | `4E6AD2B7FA2ACCDBF6E48B952017808F71ACC6B0D456DE399A09E84E49022125` |
| `apps/windows/motedeck-cpp/src/config/changes.cpp` | `8180EBBAF1EB9F2B150AD9E83AB3E1B5212F3FF45792297F7187FA6DC2C72C61` |
| `apps/windows/motedeck-cpp/src/config/changes.h` | `414B8888017A4B762F8AA83D200EE588CDF5995D199EF123607E0C591BD07A32` |
| `apps/windows/motedeck-cpp/src/config/document_codec.cpp` | `1DC6A20657EBB4011D10275F7C5152424722B4DF0C6A1B221B83C0A08E6E4D8D` |
| `apps/windows/motedeck-cpp/src/config/document_codec.h` | `68771943FB7718EEDC0E49D57ED9612E5303EA9E01AB415FF4386CFE70751381` |
| `apps/windows/motedeck-cpp/src/config/documents.h` | `4FB664EA27A54022183D8859B912C9C23C20E290FB2FBFCA0A8E4246AD862D39` |
| `apps/windows/motedeck-cpp/src/config/entity_key.cpp` | `0E5CAE22A477FE2D5AC55F59B007066F994E28E93985D27A7A4ACB001F60E815` |
| `apps/windows/motedeck-cpp/src/config/entity_key.h` | `8D8084A3415778D0C2058A99670B4F8DE2581855AD8C86D5D89ACE60047DA089` |
| `apps/windows/motedeck-cpp/src/config/mapping_internal.h` | `4217A019C88A1B5B44A6458875C7E9604970B2B329461F4E16E9BF7FA0F3F3FE` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.cpp` | `29E2C003A9D038E0251A927A7EFD78A02EA56185BF95BAC6B12B3C5CD8580DC5` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.h` | `8CE62489D3A6164FD85F8B54D110B2754E7C5725D13BFB66F86434005952B52A` |
| `apps/windows/motedeck-cpp/src/config/profile_library.cpp` | `6B433224F151AE54A9CF3CA3B9BE2217AE571954A2817681645D12EC5E734DB6` |
| `apps/windows/motedeck-cpp/src/config/remote_records.cpp` | `17F61BBF9F93DB22CBC86341B5F0B2422E3FDF18933A2FEA4419AEF641A29A91` |
| `apps/windows/motedeck-cpp/src/config/shortcuts.cpp` | `96F25ECDB5836412B16D67F3AB1DF78D0E25BA3384DE4CFF5F03B5EDA89694E6` |
| `apps/windows/motedeck-cpp/src/config/snapshot.cpp` | `7D96E96E14C5479E9EE018CF574DAE5F315F52A8816F3BC97968482282778D3E` |
| `apps/windows/motedeck-cpp/src/config/snapshot.h` | `0DE6D61C22DF41BD3C10EB45DFAE800F4F8AC533F133C1D3DA7A63CC2AE605FC` |
| `apps/windows/motedeck-cpp/src/config/snapshot_internal.h` | `F98392ED9F8AE49072B221B85D396A5D0B06FC454B0DD08677DCEAF4D22C157B` |
| `apps/windows/motedeck-cpp/tests/config/changes_tests.cpp` | `F132F165DECC3176F3A85B51B931939D048BE93F03A69B90B123554A80786761` |
| `apps/windows/motedeck-cpp/tests/config/documents_tests.cpp` | `E98881434D475F6EAF15075239CEC2D0C537FA3A51CFD84628A1044086FD2DD3` |
| `apps/windows/motedeck-cpp/tests/config/fixture.cpp` | `2EF8B94210AC64E0178E6B993ACDCBC1E7AC4EF4705E85EC996C4D7F484A1BCB` |
| `apps/windows/motedeck-cpp/tests/config/fixture.h` | `E91B9D2CEEA9B5664161608ECB45E635B9F17951F47FC40EE30A9B6621992B7B` |
| `apps/windows/motedeck-cpp/tests/config/mapping_tests.cpp` | `2B8073D5DAF62A9BE50DBC1E63DE1192B24A9571914AA3B0A85BAD536F5EDDD8` |
| `apps/windows/motedeck-cpp/tests/config/profiles_tests.cpp` | `BCB59DD6EB791D2D6D71045151DB0338F5C465692CFF468728A97D87FE9B7EFE` |
| `apps/windows/motedeck-cpp/tests/config/protection_tests.cpp` | `08D8A817401B451CC88485293113E4766CE560465BDD56CC9945762F01420C08` |
| `apps/windows/motedeck-cpp/tests/config/records_tests.cpp` | `A0E6C6B7A815638C57A94D8F5D564700C70F336EEA30F1827A60153D6CE96422` |
| `apps/windows/motedeck-cpp/tests/config/voice_tests.cpp` | `065EAA022B46FAE8960FD34C10E0438D8EFED3E8BC034B2ACA1923DBD24CB8F3` |

实施自查使用 VS 2022 v143、Qt 5.13.2 和固定 GoogleTest 头文件，18 个翻译单元经 `cl /Zs /std:c++17 /EHsc /utf-8 /W4` 检查，退出码 0。静态核对 8 组 38 个 GoogleTest 定义及 CMake 注册，新增配置库文件仍无生产 I/O、窗口、进程或日志操作。隔离副本 `git diff --check` 通过。

R02、R03 交付时 T07 复审待执行。正式双配置构建、测试发现与运行、依赖和 Release 增量在同步与独立代码复审通过后由 T08 验证。

### T07 二审处置与第四轮设计交审

第二轮受审版本为上表 30 份文件，结论 `CHANGES_REQUIRED`。已按二审完整五项意见核对第四轮文档，B 表列出原始反例及成对期望。以下条目是设计与验收约定，实际修订及复审结论另记。R07 交审时须逐项列明修改和证据。

| 二审事项 | 设计处置和复核入口 |
| --- | --- |
| 旧字符数据与文本比较 | 方案第 2、7 节按旧版 CI 固定 UCD 15.0.0，明确完整折叠、普通小写、字符串内 U+FEFF 和补充平面十进制数字。R05、A4、B1、B4–B6、B8 核对数据、许可及原文保护。 |
| 候选成员顺序 | 方案第 6 节区分实变比较和有序读回。R06、B3、B7 覆盖整体替换、迁移和新增成员。 |
| 等值注入模式 | 方案第 6 节明确实存合法模式按旧规范值比较，保留原写法。R06、B7 覆盖相同动作、更换动作与未知值。 |
| 旧浮点下溢 | 方案第 2 节分开旧布尔语义与原文数字。R06、B4、B5 核对下溢零、非零次正规数及字符串。 |
| 预览错误归属 | 方案第 6 节逐段记录实际槽，错误时不交付部分预览。R06、B8 核对三段和原有错误。 |

第四轮隔离基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。本次核对三份正文的格式和链接、R02/R03 交付摘要及第 7 节官方输入文件的版本、原字节摘要与筛选数量。005、006 引用在主仓库只读核对。未修改代码、测试、依赖、说明或许可文件，未运行构建测试。

| 文件 | 第四轮待审正文 SHA-256 |
| --- | --- |
| `specs/007-config-compatibility/spec.md` | `0A809F9FAC7CD7434C182332CD95B3D4DEE578EAC9DE85A6E4DF6F849034F361` |
| `specs/007-config-compatibility/plan.md` | `AAC2821E98DCEA5F4E5E7B29995A22C6DD498F60563C444DB7E66CF1932F1059` |
| `specs/007-config-compatibility/tasks.md` | `4C031E8A983376ECCB3576D3353940BBF2953C9AF27E2A5E81A404E0219219C9` |

### R05–R07 修订实施交审清单

隔离基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`，第四轮方案摘要见上表。以下为同步前交付，前两轮记录保留。交接时分别合并两处目标清单和根目录第三方说明，按正式待审树重新登记共享文件摘要。

| 二审项 | 实际修改与静态核对入口 |
| --- | --- |
| 1. Unicode 兼容 | 固定 UCD 15.0.0，分别使用完整折叠、旧 ASCII 词元小写匹配和 Unicode 十进制值。UTF-8 内部保留 U+FEFF。配套许可与来源登记已补。覆盖 `ProfileLibrary.UnicodeIdentity`、`VoiceDeferred.SupplementaryDigits`、`ConfigProtection.UnicodeContexts`。 |
| 2. 候选顺序 | 保持实变的无序 JSON 比较。合并前固定新增成员顺序，读回逐项比较已有顺序、键写法、嵌套动作与迁移组。覆盖 `ConfigChanges.VerifyMemberOrder` 的动作、步骤、键名拼写、新增桌面值、按键、手势、选择及迁移。 |
| 3. 等值模式 | 投影与写入复用同一旧合法后端解释。等值请求保留原成员，同批改动作保留格式，未知值与实际改值按原规则。覆盖 `ConfigChanges.StoredModeSpelling`、`StoredEquality`。 |
| 4. 浮点下溢 | 旧值解释按 binary64 判零，保留原数字词法。覆盖 `MappingView.LegacyFloatTruth` 的正负下溢、非零次正规值、上溢、普通非零数及数字字符串。 |
| 5. 预览容量 | 按实际阶段记录来源，只在三段完整成功后交付预览；原槽的首错保留。覆盖 `ConfigProtection.PreviewCapacity` 三个投影段、已知错误顺序和恢复。 |

#### Unicode 原始来源和数据复核

从方案第 7 节的官方固定版本 URL 取得三份原文，逐一匹配下列原始字节摘要。另以单独解析逻辑将交付头文件展开并逐项对照原始数据。1530 项 C/F 完整折叠（输出 1、2、3 标量分别 1426、88、16），68 个起点展开的 680 项十进制值，29 项旧空白，差异各为 0。核对 U+0130 的语言无关完整小写不会命中 ASCII 单词表。三份 Unicode 手工夹具文本另行解析，合成十进制数字和 U+FEFF 值符合预期。

| 官方文件 | SHA-256 |
| --- | --- |
| `CaseFolding.txt` | `CDD49E55EAE3BBF1F0A3F6580C974A0263CB86A6A08DAA10FBF705B4808A56F7` |
| `UnicodeData.txt` | `806E9AED65037197F1EC85E12BE6E8CD870FC5608B4DE0FFFD990F689F376A73` |
| `SpecialCasing.txt` | `78B29C64B5840D25C11A9F31B665EE551B8A499ECA6C70D770FCAD7DD710F494` |
| `LICENSE.txt`（官方 Unicode License v3） | `E7A93B009565CFCE55919A381437AC4DB883E9DA2126FA28B91D12732BC53D96` |

许可副本与官方原文逐字节相同，为 1995 字节；相对主工作区的第三方说明增加 497 字节。按固定标量类型计算静态表数据为 24,868 字节。正式构建和 Release 静态库测量归 T08。构建与运行没有新增 Python、ICU、外部字符表读取或下载步骤。

#### 文件摘要

| 相对仓库根目录的文件 | 新修订版 SHA-256 |
| --- | --- |
| `THIRD_PARTY_NOTICES.md` | `CB25F3B90E0FCDED5B4B4CDFCB9B457DD6444C226674FCD169D80FD9AFF61153` |
| `THIRD_PARTY_LICENSES/Unicode-15.0.0/LICENSE.txt` | `E7A93B009565CFCE55919A381437AC4DB883E9DA2126FA28B91D12732BC53D96` |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `069EC31D6E89BBA2861A8257B3E5E77B99CF711AC84081CAA827ED0E2292029B` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `19DD98AF9D29034C3DA4FCA0D6C8508E19271CD2E3E363C2C8AA3EBC06292887` |
| `apps/windows/motedeck-cpp/src/config/actions.cpp` | `FD3A26086695279089A724F468F16BD1AE1785B0A48D1B9A0E3B9EB7C4680142` |
| `apps/windows/motedeck-cpp/src/config/candidate_verification.cpp` | `645841D7EEF006368741C380DEC9D279E624EC0E3DBDAB686383D8197E44F772` |
| `apps/windows/motedeck-cpp/src/config/candidate_verification.h` | `DC57C2345FBD14F29DEEF99642A9798451084718AB059ED6D73DBD64311BE607` |
| `apps/windows/motedeck-cpp/src/config/changes.cpp` | `63D56A263256DAD92E16B71FA0F9DED3F8A748D4AB830B03289DA4AFEA0C8CC5` |
| `apps/windows/motedeck-cpp/src/config/changes.h` | `414B8888017A4B762F8AA83D200EE588CDF5995D199EF123607E0C591BD07A32` |
| `apps/windows/motedeck-cpp/src/config/document_codec.cpp` | `04C502E4FF181306480EDB1FBD2E9726AFF0CD0040014FA12C88E9DD96091D4A` |
| `apps/windows/motedeck-cpp/src/config/document_codec.h` | `0BFDA4240293A3D2F707A72D1B8B9DA24F7C7FB8D4E832C71365AF6DB8B23E76` |
| `apps/windows/motedeck-cpp/src/config/documents.h` | `4FB664EA27A54022183D8859B912C9C23C20E290FB2FBFCA0A8E4246AD862D39` |
| `apps/windows/motedeck-cpp/src/config/entity_key.cpp` | `0E5CAE22A477FE2D5AC55F59B007066F994E28E93985D27A7A4ACB001F60E815` |
| `apps/windows/motedeck-cpp/src/config/entity_key.h` | `8D8084A3415778D0C2058A99670B4F8DE2581855AD8C86D5D89ACE60047DA089` |
| `apps/windows/motedeck-cpp/src/config/mapping_internal.h` | `E9BCF02F0A0254D6030FB3771ECEE6064785FD0135C969F3760D6D66FB0BB741` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.cpp` | `E4B65B113A46AF132DC5B83A1583B9FD076925747DB18D1C46AA204AFA51CB01` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.h` | `8CE62489D3A6164FD85F8B54D110B2754E7C5725D13BFB66F86434005952B52A` |
| `apps/windows/motedeck-cpp/src/config/profile_library.cpp` | `6B433224F151AE54A9CF3CA3B9BE2217AE571954A2817681645D12EC5E734DB6` |
| `apps/windows/motedeck-cpp/src/config/remote_records.cpp` | `5FAB7B6CD49CF0CF2869F066DDA1D06A235CA0EA46FCE075409E7E6232E3866F` |
| `apps/windows/motedeck-cpp/src/config/shortcuts.cpp` | `C2E58D51FD5865CD6C3E1135C86B8F51A1AEE366F8BD352AF0581DF42961514E` |
| `apps/windows/motedeck-cpp/src/config/snapshot.cpp` | `C09205FCDB98F331958D92B40F59D52F176DF695AACFF07503E1638D6FDFD44E` |
| `apps/windows/motedeck-cpp/src/config/snapshot.h` | `0DE6D61C22DF41BD3C10EB45DFAE800F4F8AC533F133C1D3DA7A63CC2AE605FC` |
| `apps/windows/motedeck-cpp/src/config/snapshot_internal.h` | `275D564B7E23FAEE81D390856B2D1824AF201BA1F83CB4AA1DF6D5A0AC03B8FE` |
| `apps/windows/motedeck-cpp/src/config/unicode_data.h` | `15A8AB013776B648822EBB176888A54B3D10E8689A87276836793367311A9745` |
| `apps/windows/motedeck-cpp/tests/config/changes_tests.cpp` | `31DE402C811750891E1235E4036EFE32481D9C8EBEB8B8DDC437A9DC67512060` |
| `apps/windows/motedeck-cpp/tests/config/documents_tests.cpp` | `E98881434D475F6EAF15075239CEC2D0C537FA3A51CFD84628A1044086FD2DD3` |
| `apps/windows/motedeck-cpp/tests/config/fixture.cpp` | `2EF8B94210AC64E0178E6B993ACDCBC1E7AC4EF4705E85EC996C4D7F484A1BCB` |
| `apps/windows/motedeck-cpp/tests/config/fixture.h` | `E91B9D2CEEA9B5664161608ECB45E635B9F17951F47FC40EE30A9B6621992B7B` |
| `apps/windows/motedeck-cpp/tests/config/mapping_tests.cpp` | `A5560640AC65F6850BF6FBF275C66083C2A1A41C65CD50D589F3EECBFF217BDE` |
| `apps/windows/motedeck-cpp/tests/config/profiles_tests.cpp` | `48F33165826282F165B9560C834219816AD2FD87D3F1AE02390DDD8C89E4B74C` |
| `apps/windows/motedeck-cpp/tests/config/protection_tests.cpp` | `9FBF95C872D99623F449D9E26C05EE6E2E934EEC9E17D73CBAE9C1AA2D88D5C8` |
| `apps/windows/motedeck-cpp/tests/config/records_tests.cpp` | `A0E6C6B7A815638C57A94D8F5D564700C70F336EEA30F1827A60153D6CE96422` |
| `apps/windows/motedeck-cpp/tests/config/voice_tests.cpp` | `12C605542F20F32A8EC5BAF5378F5B7A2FA6E4F623178375C0CFDDB13B159688` |

隔离副本使用 VS 2022 v143、Qt 5.13.2 和固定 GoogleTest 头文件，18 个 C++ 翻译单元执行 `cl /Zs /std:c++17 /EHsc /utf-8 /W4`，退出码 0。静态核对 8 组 45 个 GoogleTest 定义、目标路径和生产模块边界。`git diff --check` 通过。未配置 CMake、链接、运行 GoogleTest 或 CTest，也未测 Release 产物。

T07 待按当前版本复审。同步及独立代码复审通过后，由 T08 执行 A、B 的独立验收。

### T07 三审后 Quicker URI 修订交审

基准仍为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。第四轮获批正文和 R05–R07 清单保留。三审唯一阻断属于 AC-04、AC-05，沿用方案第 2、4 节，验收要求不变。

实体、应用库和新写入共用 Quicker URI 校验和投影逻辑。按原字符串的 Unicode 标量确定前缀边界，对该片段完整折叠；视图输出标准前缀和原后缀。相邻编辑保留 URI 原始 JSON 字节。新增 `ConfigChanges.QuickerUnicodePrefix`，覆盖 U+212A 的直接 UTF-8 和 JSON 转义、精确后缀、保真、无标识拒绝和新写入。

以下四份文件采用修订摘要。R05–R07 清单其余 29 份文件摘要仍匹配，共 33 份交审文件。

| 相对仓库根目录的文件 | 本轮 SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/config/actions.cpp` | `5A4FCA0EBA5F85508C54605F5B72FA8D9E90DDCAA9989B90C2BF05E82565C805` |
| `apps/windows/motedeck-cpp/src/config/mapping_internal.h` | `5A75DE33DC68BDD2D365D0B15897407FEA49C7C6B0E3357F322E1B4C4FC1BA4F` |
| `apps/windows/motedeck-cpp/src/config/mapping_view.cpp` | `06C7B17C5B501CA5A94A93A4220B8EA933DABCA396EEDFD0B2B207B904439376` |
| `apps/windows/motedeck-cpp/tests/config/changes_tests.cpp` | `3B76B40EA6D8D2D783EDB7DCB570161D6CBAB4DF718A431A72790D1D75A2A2E6` |

VS 2022 v143 与 Qt 5.13.2 下，18 个 C++ 翻译单元执行 `cl /Zs /std:c++17 /EHsc /utf-8 /W4`，退出码 0。对照旧版正规化函数和独立 JSON 读取复核四种正反夹具，静态核对 8 组 46 个用例定义。`git diff --check` 通过。双配置构建、测试运行和 Release 比较待 T07 独立代码复审通过后由 T08 执行。

### 逐项验收

| 验收项 | 实施任务及拟用证据 | Debug 实际命令与结果 | Release 实际命令与结果 | 失败原因或证据位置 |
| --- | --- | --- | --- | --- |
| AC-01 | T02、T03、T06、R05，B1、B8 | 配置专项通过 | 配置专项通过 | `LegacyDocuments` 3/3，另核对 `ConfigProtection.InvalidDocuments` 的空文件和读错。 |
| AC-02 | T02、T03、T06，B2、B3 | 配置专项通过 | 配置专项通过 | `EntityKey` 2/2，`RemoteRecords` 4/4。独立复算 3 个向量，旧版 9 种合法形式和 6 种拒绝形式符合预期。 |
| AC-03 | T03、T05、T06、R02、R06，B3、B7 | 配置专项通过 | 配置专项通过 | `RemoteRecords` 4/4，旧端点、未分配数据及移除与重加后的归属符合预期。 |
| AC-04 | T03–T06、R02、R05、R06，B4、B7 | 配置专项通过 | 配置专项通过 | `MappingView` 6/6，快捷键与后端写入、损坏隔离及 `QuickerUnicodePrefix` 均通过。 |
| AC-05 | T04–T06、R02、R05、R06，B5、B7 | 配置专项通过 | 配置专项通过 | `ProfileLibrary` 7/7，版本、稀疏继承、显式禁用和旧动作有效性符合预期。 |
| AC-06 | T04–T06、R02、R05、R06，B5、B6、B8 | 配置专项通过 | 配置专项通过 | `VoiceDeferred` 6/6，`PreviewLayers` 通过，语音原值、顺序和归属保持。 |
| AC-07 | T05、T06、R02、R06，B3、B7、B8 | 配置专项通过 | 配置专项通过 | `ConfigChanges` 10/10，候选槽集、顺序、归属、拒绝无候选和原基准重试均通过。 |
| AC-08 | T02–T06、R02、R05、R06，B1、B2、B6、B7、B8 | 配置专项通过 | 配置专项通过 | `ConfigProtection` 8/8，错误及预览核对通过。独立配置复跑 10 类合成标记零命中，临时目录零残留。 |
| AC-09 | T02、T06、R03、R05、R07，A 及 B 全组 | 构建通过，配置 46/46，全量 93/93 | 构建通过，配置 46/46，全量 93/93 | 四程序 Release 文件大小、文件集和导入 DLL 的变化均为 0。Qt 边界、离线归档和 Unicode 表验证见下节。 |

本表只确认合成文件与库级检查。C1–C4 分别回链后续规格的实际证据。未执行的硬件或桌面项目不计入本表的通过数。

### T08 · 独立隔离预验收

`verify_007` 于 2026-12-27 以 `code_review_007` 四审通过的交付执行 A、B。隔离基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。按 R05–R07 原清单和 Quicker URI 修订清单复算，修订 4 份及其余 29 份均匹配，无其他实施变更。第四轮获批的需求和方案摘要分别为 `0A809F9FAC7C`、`AAC2821E98DC`，获批清单正文摘要为上方审批记录的 `4C031E8A9833`。本轮验证前含实施记录的清单文件为 `E4456E8F8714`。

Windows x64，Visual Studio 2022 v143，MSVC 19.44.35214.0，MSBuild 17.14.18，Windows SDK 10.0.26100.0，CMake/CTest 3.24.2，Qt 5.13.2 MSVC x64，C++17。离线 GoogleTest v1.14.0 归档的 SHA-256 为 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`。离屏插件和 Debug、Release 两组 Qt 导入库检查与链接探针均通过。

沿用 A 的 Qt 环境准备和 `$options`，从隔离仓库根目录执行以下命令。在 `-C $mode` 下分别使用 Debug 和 Release。以 JSON 发现列表核对 43 个 B 表用例及 `SlotBomRoundTrip`、`StoredModeSpelling`、`QuickerUnicodePrefix`，每项发现一次，配置用例各有 30 秒超时。未发现跳过、禁用或超时。底层三个原测试组的计数为 core 3、buttons 1、ui 1。`git diff --check` 通过。

```powershell
$build = '.build/t03a-t08-verify'
cmake -B $build @options
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel 3 --verbose
    ctest --test-dir $build -C $mode -N
    ctest --test-dir $build -C $mode --show-only=json-v1
    foreach ($group in 'config', 'core', 'buttons', 'ui') {
        ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
}
```

| 验收项 | 通过的合成用例与证据 | Debug | Release |
| --- | --- | --- | --- |
| AC-01 | B1、B8。`LegacyDocuments` 3 项及 `ConfigProtection.InvalidDocuments` 覆盖缺失、旧版、BOM、原数字字节和读失败。 | 通过 | 通过 |
| AC-02 | B2、B3。`EntityKey` 2 项和 `RemoteRecords` 4 项。另用 `Get-FileHash -InputStream` 独立复算 3 个网络序向量，旧版 `container_key` 的 9 个合法形式匹配，6 个无效形式均拒绝。 | 通过 | 通过 |
| AC-03 | B3、B7。`RemoteRecords` 核对选中、切换、移除和恢复，有主、无主、非活动项及端点归属。 | 通过 | 通过 |
| AC-04 | B4、B7。`MappingView` 6 项和 `ConfigChanges` 的快捷键、后端及 Quicker URI 用例。另调用旧版 `normalize_quicker_uri` 核对 Unicode 前缀的两个有效和两个无标识样本。 | 通过 | 通过 |
| AC-05 | B5、B7。`ProfileLibrary` 7 项及 Quicker URI 用例验证版本、稀疏覆盖、继承、禁用、应用字段和旧文案语义。 | 通过 | 通过 |
| AC-06 | B5、B6、B8。`VoiceDeferred` 6 项及 `ConfigProtection.PreviewLayers` 核对语音占位的原值、归属、防改写、普通手势独立和安全预览。 | 通过 | 通过 |
| AC-07 | B3、B7、B8。`ConfigChanges` 10 项覆盖候选槽集、等值、陈旧请求、容量、重试、原基准和读回成员顺序。 | 通过 | 通过 |
| AC-08 | B1、B2、B6、B7、B8。`ConfigProtection` 8 项覆盖异常、隐私、只读预览、分配失败归属和回退。另以 `ctest --test-dir $build -C $mode -R '^config[.]' --verbose --no-tests=error` 运行完整配置组，扫描 10 类合成标记或键，命中 0，隔离临时目录残留 0。 | 通过 | 通过 |
| AC-09 | A 与 B 全组。CMake 目标图、两配置的链接命令和 `dumpbin /dependents` 均确认配置库仅被配置测试链接，配置测试的 Qt 导入仅 Core。排除 Qt 路径后 core、buttons 原测试分别通过 3 项、1 项。 | 配置 46/46，全量 51/51 | 配置 46/46，全量 51/51 |

旧版对照另用 `python -B -X utf8 -m unittest` 在隔离临时目录执行 `tests.test_config`、`tests.test_remote_settings`、`tests.test_app_profiles`、`tests.test_key_mapping` 和 `tests.test_open_source_release` 中第三方说明与许可包的两项检查，共 178/178 通过。只用合成数据。配置源码及目标图检查符合英文文案、具名函数和库级边界，夹具按临时目录生命周期清理。另在 `.build/t03a-t08-no-python` 加 `-DCMAKE_DISABLE_FIND_PACKAGE_Python3=ON`，以同一归档分别构建 `motedeck_config_tests`，两配置配置组各通过 46/46。

从 `git archive e2f511f` 提取接入前 CMake 和 C++ 源树，用相同 `$options` 在 `.build/t03a-t08-baseline/b` 构建四个 Release 入口。`dumpbin /dependents` 比对每个入口的 DLL 导入列表，四项均相同。`bin/Release` 新增文件为 0，四程序合计变化 0 字节。基准与候选的每个 Release 入口均出现 Qt 启动库缺少 `qtmain.pdb` 的既有 `LNK4099` 警告，链接均成功。

| 产物 | 基准字节 | 验证字节 | 差值 |
| --- | ---: | ---: | ---: |
| `MoteDeckWidget.exe` | 20,480 | 20,480 | 0 |
| `MoteDeckService.exe` | 14,848 | 14,848 | 0 |
| `MoteDeckReceiver.exe` | 14,336 | 14,336 | 0 |
| `MoteDeckWatchdog.exe` | 14,336 | 14,336 | 0 |
| `motedeck_config.lib`（Release） | — | 3,682,448 | — |
| `motedeck_config_tests.exe`（Release） | — | 1,153,024 | — |
| `motedeck_config.lib`（Debug） | — | 13,320,788 | — |
| `motedeck_config_tests.exe`（Debug） | — | 4,000,768 | — |
| Unicode License v3 文本 | 0 | 1,995 | +1,995 |
| `THIRD_PARTY_NOTICES.md` | 14,194 | 14,691 | +497 |

复核本地已核定的 UCD 15.0.0 三份原文与方案第 7 节的 SHA-256，逐条比较 1,530 项 C/F（1、2、3 标量分布 1,426/88/16）、680 项 Nd（68 个起点）、29 项空白，差异均为 0。U+0130 的语言无关映射符合来源。许可证与本地官方原件逐字节相同，摘要匹配 R05–R07 记录。`dumpbin /symbols` 的 Release 静态库段确认三个表的实际数据占用分别为 24,480、272、116 字节，共 24,868 字节。库及测试程序单独计量，四个发布入口均未链接配置库。

证据保存在隔离构建目录的 `evidence/`，包括 `discovery-*.txt`、`test-*-*.txt`、`targets.dot`、`link-dependencies.json`、`release-exe-manifest.json` 和 `test-imports.json`。正式验收表与 T08 保持待完成。同步主工作区后须复核共享 CMake 清单、第三方说明及受审身份，再执行主工作区的 Debug、Release 全量回归和发布比较。Service 接线和硬件检查沿用 C1–C4 的任务。

### 主工作区同步交审

授权同步基准为 `d3df3028c50479a225f55781ba7470b2e6306092`，隔离来源为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498` 的 T07 四审通过和 T08 独立隔离预验收版本。隔离副本保留。

| 环节 | 记录 | 进度 |
| --- | --- | --- |
| 主工作区同步 | `implement_007`，2026-12-27。30 份新增配置、测试及许可文件与隔离版摘要一致。两份 CMake 和第三方说明仅追加 007 已审条目。 | 已交审 |
| 主工作区代码复核 | `code_review_007`，核对四审通过的代码、同步后 33 份文件、三份获批正文和三份共享文件增量。 | `PASS` |
| 主工作区双配置验收 | `verify_007`，2026-12-27。配置专项、全量回归、旧版对照、隐私、依赖和 Release 产物比较通过。 | `PASS` |

需求、方案、任务正文分别匹配 `0A809F9FAC7C`、`AAC2821E98DC`、`4C031E8A9833`。以下列出同步后主工作区 33 份交审文件的完整摘要。

| 主工作区相对路径 | SHA-256 | 相对隔离交付 |
| --- | --- | --- |
| `THIRD_PARTY_NOTICES.md` | `CB25F3B90E0FCDED5B4B4CDFCB9B457DD6444C226674FCD169D80FD9AFF61153` | 仅合入 007 条目 |
| `THIRD_PARTY_LICENSES/Unicode-15.0.0/LICENSE.txt` | `E7A93B009565CFCE55919A381437AC4DB883E9DA2126FA28B91D12732BC53D96` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `FF164410070370CFDE97BC168E19E9FB2C42B096FC3C3FA9C7EA3AC2B87FA0C0` | 仅合入 007 条目 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `30A2AF0D617A69A1E3D7EC1F320B3E6BE2BF3EAFBB059EDEFC0E4D4005DF54A9` | 仅合入 007 条目 |
| `apps/windows/motedeck-cpp/src/config/actions.cpp` | `5A4FCA0EBA5F85508C54605F5B72FA8D9E90DDCAA9989B90C2BF05E82565C805` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/candidate_verification.cpp` | `645841D7EEF006368741C380DEC9D279E624EC0E3DBDAB686383D8197E44F772` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/candidate_verification.h` | `DC57C2345FBD14F29DEEF99642A9798451084718AB059ED6D73DBD64311BE607` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/changes.cpp` | `63D56A263256DAD92E16B71FA0F9DED3F8A748D4AB830B03289DA4AFEA0C8CC5` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/changes.h` | `414B8888017A4B762F8AA83D200EE588CDF5995D199EF123607E0C591BD07A32` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/document_codec.cpp` | `04C502E4FF181306480EDB1FBD2E9726AFF0CD0040014FA12C88E9DD96091D4A` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/document_codec.h` | `0BFDA4240293A3D2F707A72D1B8B9DA24F7C7FB8D4E832C71365AF6DB8B23E76` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/documents.h` | `4FB664EA27A54022183D8859B912C9C23C20E290FB2FBFCA0A8E4246AD862D39` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/entity_key.cpp` | `0E5CAE22A477FE2D5AC55F59B007066F994E28E93985D27A7A4ACB001F60E815` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/entity_key.h` | `8D8084A3415778D0C2058A99670B4F8DE2581855AD8C86D5D89ACE60047DA089` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/mapping_internal.h` | `5A75DE33DC68BDD2D365D0B15897407FEA49C7C6B0E3357F322E1B4C4FC1BA4F` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/mapping_view.cpp` | `06C7B17C5B501CA5A94A93A4220B8EA933DABCA396EEDFD0B2B207B904439376` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/mapping_view.h` | `8CE62489D3A6164FD85F8B54D110B2754E7C5725D13BFB66F86434005952B52A` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/profile_library.cpp` | `6B433224F151AE54A9CF3CA3B9BE2217AE571954A2817681645D12EC5E734DB6` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/remote_records.cpp` | `5FAB7B6CD49CF0CF2869F066DDA1D06A235CA0EA46FCE075409E7E6232E3866F` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/shortcuts.cpp` | `C2E58D51FD5865CD6C3E1135C86B8F51A1AEE366F8BD352AF0581DF42961514E` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/snapshot.cpp` | `C09205FCDB98F331958D92B40F59D52F176DF695AACFF07503E1638D6FDFD44E` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/snapshot.h` | `0DE6D61C22DF41BD3C10EB45DFAE800F4F8AC533F133C1D3DA7A63CC2AE605FC` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/snapshot_internal.h` | `275D564B7E23FAEE81D390856B2D1824AF201BA1F83CB4AA1DF6D5A0AC03B8FE` | 逐字节一致 |
| `apps/windows/motedeck-cpp/src/config/unicode_data.h` | `15A8AB013776B648822EBB176888A54B3D10E8689A87276836793367311A9745` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/changes_tests.cpp` | `3B76B40EA6D8D2D783EDB7DCB570161D6CBAB4DF718A431A72790D1D75A2A2E6` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/documents_tests.cpp` | `E98881434D475F6EAF15075239CEC2D0C537FA3A51CFD84628A1044086FD2DD3` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/fixture.cpp` | `2EF8B94210AC64E0178E6B993ACDCBC1E7AC4EF4705E85EC996C4D7F484A1BCB` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/fixture.h` | `E91B9D2CEEA9B5664161608ECB45E635B9F17951F47FC40EE30A9B6621992B7B` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/mapping_tests.cpp` | `A5560640AC65F6850BF6FBF275C66083C2A1A41C65CD50D589F3EECBFF217BDE` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/profiles_tests.cpp` | `48F33165826282F165B9560C834219816AD2FD87D3F1AE02390DDD8C89E4B74C` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/protection_tests.cpp` | `9FBF95C872D99623F449D9E26C05EE6E2E934EEC9E17D73CBAE9C1AA2D88D5C8` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/records_tests.cpp` | `A0E6C6B7A815638C57A94D8F5D564700C70F336EEA30F1827A60153D6CE96422` | 逐字节一致 |
| `apps/windows/motedeck-cpp/tests/config/voice_tests.cpp` | `12C605542F20F32A8EC5BAF5378F5B7A2FA6E4F623178375C0CFDDB13B159688` | 逐字节一致 |

### T08 · 主工作区正式验收

`verify_007` 于 2026-12-27 在 `d3df3028c50479a225f55781ba7470b2e6306092` 上验证 `code_review_007` 同步后独立复核通过的交付。验证前任务文件摘要为 `9AF7E936ED54`。按同步清单复算 33 份文件，差异为 0。需求及方案文件摘要仍为 `0A809F9FAC7C`、`AAC2821E98DC`，获批清单正文为 `4C031E8A9833`。验收后复核同一份实施清单。

使用 Windows x64、Visual Studio 2022 v143、MSVC 19.44.35214.0、MSBuild 17.14.18、Windows SDK 10.0.26100.0、C++17、CMake/CTest 3.24.2 和 Qt 5.13.2 MSVC x64。GoogleTest v1.14.0 使用本地归档，SHA-256 匹配 A。两套 Qt 导入库与离屏插件匹配，链接探针均通过。

沿用 A 的环境准备与 `$options`，在主工作区根目录执行下列命令。通过 `-N` 与 JSON 列表核对 43 个 B 表用例和 3 个补充用例，全部发现一次。两个配置的 `config`、`core`、`buttons`、`ui` 分别通过 46、23、1、1 项。全量包含 `diagnostics` 22 项，各通过 93/93。无跳过、禁用或超时。`git diff --check` 通过。

```powershell
$build = '.build/t03a-t08-d3df302'
cmake -B $build @options --graphviz="$build/evidence/targets.dot"
foreach ($mode in 'Debug', 'Release') {
    cmake --build $build --config $mode --parallel 3 --verbose
    ctest --test-dir $build -C $mode -N
    ctest --test-dir $build -C $mode --show-only=json-v1
    foreach ($group in 'config', 'core', 'buttons', 'ui') {
        ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error
    }
    ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
}
```

在独立的 `config-privacy-temp` 中对两个配置分别运行 `ctest --test-dir $build -C $mode -R '^config[.]' --verbose --no-tests=error`。每个配置扫描 10 类合成标记及键，输出命中 0，临时目录残留 0。旧版对照以 `python -B -X utf8 -m unittest` 在独立的临时目录运行 `test_config`、`test_remote_settings`、`test_app_profiles`、`test_key_mapping` 及 `test_open_source_release` 的说明和许可检查，通过 178/178。另核对 3 个身份向量、9 种有效形式、6 种拒绝形式和 Quicker URI 两组有效及两组拒绝样本。旧版对照临时目录残留 0。

CMake 目标图与两种配置的实际链接命令确认配置库依赖 Core、普通按键表和 Qt Core，仅配置测试链接该库。`dumpbin /dependents` 确认配置测试只导入对应配置的 Qt Core。移除 Qt 路径后单独执行 core 和 buttons 测试，两配置均通过 23/23 和 1/1。另在 `.build/t03a-nopy-d3df302` 加 `-DCMAKE_DISABLE_FIND_PACKAGE_Python3=ON`，两配置重新构建 `motedeck_config_tests` 并运行配置专项，各通过 46/46。生产配置源码和目标无窗口、生产文件 IO 或语音服务调用。新增配置测试使用合成文件并由临时目录夹具清理。

从 `git archive d3df302` 提取接入前的工程源码，以同一工具链、归档和配置选项在 `.build/t03a-baseline-d3df302/b` 构建 Release 四入口。四个程序的 `dumpbin /dependents` 列表相同，`bin/Release` 新增文件为 0，四程序合计变化 0 字节。基准和候选的 Release 链接各有四个 Qt 启动库缺少 `qtmain.pdb` 的 `LNK4099` 警告，链接均成功。

| 产物 | 基准字节 | 主工作区字节 | 差值 |
| --- | ---: | ---: | ---: |
| `MoteDeckWidget.exe` | 20,480 | 20,480 | 0 |
| `MoteDeckService.exe` | 14,848 | 14,848 | 0 |
| `MoteDeckReceiver.exe` | 14,336 | 14,336 | 0 |
| `MoteDeckWatchdog.exe` | 14,336 | 14,336 | 0 |
| `motedeck_config.lib`（Release） | — | 3,681,048 | — |
| `motedeck_config_tests.exe`（Release） | — | 1,151,488 | — |
| `motedeck_config.lib`（Debug） | — | 13,319,408 | — |
| `motedeck_config_tests.exe`（Debug） | — | 3,987,456 | — |
| `THIRD_PARTY_LICENSES/Unicode-15.0.0/LICENSE.txt` | 0 | 1,995 | +1,995 |
| `THIRD_PARTY_NOTICES.md` | 14,194 | 14,691 | +497 |

逐条复算 [UCD 15.0.0 原始数据](https://www.unicode.org/Public/15.0.0/ucd/) 的摘要及交付表。1,530 项 C/F 折叠、680 项十进制数、29 项空白和 U+0130 特殊小写均与来源匹配。[Unicode License v3 原文](https://www.unicode.org/license.txt) 与仓库文件逐字节一致。`dumpbin /symbols` 确认 Release 静态库三个表段为 24,480、272、116 字节，总计 24,868 字节。UCD 原文只用于独立核对，构建与测试使用已交审的静态表及本地 GoogleTest 归档。

证据见 `.build/t03a-t08-d3df302/evidence/` 的发现列表、分组及全量结果、`privacy-config-only-*.txt`、`targets.dot`、`link-dependencies.json`、`release-manifest.json` 与 `unicode-and-legacy.json`。T07、T08 与 002 T03a 第一阶段库级交付通过。Service 的事务写入和恢复、界面和设备接线、第二阶段故障注入、语音与硬件验收沿用 C1–C4。

### 独立修复 F · 复现证据与交审版本

2026-12-27，设计者 `t03a_design` 核对 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14` 工作树。`src/config/entity_key.cpp` 与 `710c92a` 交付一致，SHA-256 为 `0E5CAE22A477FE2D5AC55F59B007066F994E28E93985D27A7A4ACB001F60E815`。以下为 `implement_012a` 已有的隔离复现材料，设计阶段仅静态核对，没有执行构建或测试。

本地 `.build/work-012a/.build/provider-007/` 中的最终探针只用 `motedeck_config`、Qt Core 和供栈诊断的 DbgHelp，不含 012 对象。VS 2022 x64、v143、Qt 5.13.2。分别启动 `provider_007_probe.exe p <index>` 与 `provider_007_probe.exe c <index>`，按 `-1, 0, 1, 2, 3, 4` 记录退出码。`-1` 为不注入。10 仅表示原因是 Capacity，11 仅表示返回键，12 为其他错误，13 为逸出的分配异常，14 为终止处理器退出，15 为其他异常。旧探针未检查完整键值、阶段和槽，这些由 F05 补验。

| 入口 | Debug | Release |
| --- | --- | --- |
| p · 解析 | `11 10 10 14 11 11` | `11 10 11 11 11 11` |
| c · 容器 | `11 14 11 11 11 11` | `11 11 11 11 11 11` |

直接按 const 引用接收时，只有 Debug 的 p2、c0 在库返回途中进入 `_Alloc_proxy` 并终止。早期探针的 p3、c1 源于调用端三目表达式增加的移动，已排除。Release 在两处均未重现终止，不能据此推断覆盖了 Qt DLL 内部分配。

| 临时证据 | SHA-256 |
| --- | --- |
| `provider_007_probe.cpp` | `ABB0FCBE64B0E62FAE38A74CEFEAAAB5BB1C9DE74432596EAC365ED0A7B0D076` |
| `CMakeLists.txt` | `C64479F2C1F61A4A2F00265C4E151139DAA859B3DB118F2F842A69F67BD65802` |
| `result-Debug.txt` | `8DFBE5B313C2BC25DA0406B645AFB5119CC9892C34E10CE03586DB6AB91DE839` |
| `result-Release.txt` | `801E45E13D07FB4AF331F1EB877DB85C4FF0124243039A587C66BE5B9F763EEA` |
| `stack-Debug.txt` | `345182C0683E236C0783AA35F6E56D4A1FB9AA73D5221F28A539D4EFD930D7DF` |

本次方案仅涉及 `specs/007-config-compatibility/`，按本节开头约定计算。

| F01 交审文件 | SHA-256 |
| --- | --- |
| `spec.md` | `0730E4314C10620361D8AB8E175E5BEC61961947EDF617218335D9908C0092B0` |
| `plan.md` | `9E220E9D40076A04A66E38218C797EA02705C415A363E368F89F81FAD2CE442C` |
| `tasks.md` 正文 | `B96444A5D33D4DE4E6A98D1D16B239ECDF398CC6D162DE7964C500E284946984` |

### F · 独立审查与验收留档

逐轮追加角色、代理、日期、受审版本、实际命令、结果、未通过原因及处置。F01 由 `review_007_capacity` 于 2026-12-27 独立审查，结论 `PASS`，受审三份正文摘要与上表一致。F02–F03 已实施，三项交审清单与实施者自查见下节。F04 由 `code_review_007f` 对 `3329a94` 的三份隔离交付独立审查，结论 `PASS`。主工作区同步版本待独立复核。F05 待独立验证。F06 待拆分交付与 012 交接。

### F02–F03 · 实施交审

`implement_007` 于 2026-12-27 在隔离副本实施，基准 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14`。F01 三份获批正文匹配。原实现文件摘要 `0E5CAE22A477FE2D5AC55F59B007066F994E28E93985D27A7A4ACB001F60E815`。提交独立 F04 复核。

| 文件 | SHA-256 | 变更 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/src/config/entity_key.cpp` | `06C287EA58A89510FD463B210142C5EE968F05C8BEDB7333047AC0BB8ADB452C` | 在两个已有 try 内返回原位复制的结果纯右值，共用具名私有函数。Qt 十六进制字节由具名对象持有至构造结束。 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `16E16D2EC5A6CBF60ED3C7A43B2B63A5C523CD425D53089EABAD1D7C90A8855B` | 在原测试目录追加独立目标，沿用 config. 前缀和现有发现规则。 |
| `apps/windows/motedeck-cpp/tests/config/entity_key_allocation_tests.cpp` | `6F571E72442FF7C3989F03D370098133955CC8BF110C607E846B702BF81AE67E` | 原失败位置、全部实测分配位置和边界扫描、非法输入优先拒绝，含输入寿命及同进程重试。 |

静态核对四项测试名和 CTest 前缀。注入只在专用测试翻译单元，成对替换普通分配释放。输入和视图在注入前准备，调用结果直接绑定到 const 引用；两类守卫恢复注入和终止处理器。可打印内容仅为用例上下文及计数。测试关闭时仍由现有 BUILD_TESTING 门禁隔离测试目录。

在 VS 2022 v143 x64、Qt 5.13.2 和既有 GoogleTest 头文件下，对两份实现与测试翻译单元执行 `cl /Zs /std:c++17 /EHsc /utf-8 /W4`。分别用 `/MDd` 与 `/MD /DNDEBUG`，退出码均为 0。`git diff --check` 通过。F05 的旧版复现、实际故障命中、双配置验证、关闭测试和产物比较待独立执行。

### F · 主工作区同步交审

`implement_007` 于 2026-12-27 将 F02–F03 已审增量同步至主工作区 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9`。隔离副本以 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14` 为基准，保留其 F04 审查结论和原始三份摘要。

主工作区原测试清单摘要为 `4C54A905AA87024CA0280F9BB73F9491EC87FD4D7F0C00D834E2B04DCD802459`。同步后原清单和 009 A 内容逐字节保留，文件末尾追加 F 已审目标。生产文件及测试源码与隔离版逐字节一致。

| 主工作区交审文件 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/config/entity_key.cpp` | `06C287EA58A89510FD463B210142C5EE968F05C8BEDB7333047AC0BB8ADB452C` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `19A211355E3D4BB425D0FBE92BE6AB9B2D8634B71F26EE4061136A669F5EA8C7` |
| `apps/windows/motedeck-cpp/tests/config/entity_key_allocation_tests.cpp` | `6F571E72442FF7C3989F03D370098133955CC8BF110C607E846B702BF81AE67E` |

主工作区独立复核及 F05 正式验收待执行。

| F05 验收 | 证据要求 | Debug | Release |
| --- | --- | --- | --- |
| AC-10 | B2 两项、两入口精确值和输入寿命 | 待验证 | 待验证 |
| AC-11 | 旧版两个子进程退出码，修复版四项的实测分配数、命中、无槽错误及边界 | 待验证 | 待验证 |
| AC-12 | 非法输入、保留旧值、各次故障后的同进程重试 | 待验证 | 待验证 |
| AC-13 | 专项发现、配置及全量回归、诊断隐私、生产目标隔离，Release 另记关闭测试和体积对照 | 待验证 | 待验证 |

### F04 · 主工作区独立代码复审

`code_review_007f` 于 2026-12-27 独立复核主工作区基准 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9` 和上表三份文件，结论 `PASS`。生产与测试源码的 SHA-256 与隔离交付一致。共享 CMake 清单在该基准上仅追加已经审查的专用目标，包含原有的 009 A 内容。隔离版和主工作区分别按各自清单摘要留证。

### F05 · 独立验收

`verify_007f` 于 2026-12-27 按 F05 步骤完成 AC-10 至 AC-13，结论 `PASS`。使用 Windows x64、VS 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、CMake/CTest 3.24.2、Qt 5.13.2 MSVC x64，语言 `zh_CN`。Debug 用 `/MDd`，Release 用 `/MD`，两配置的 Qt 链接探针均通过。测试使用本地 GoogleTest 1.14.0 原始归档，SHA-256 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`。

用 `git archive` 提取旧版 `3329a94f63f72ef2808220a9fe0d7aeffa10fa14` 和紧邻交付前的集成基线 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9`。旧版只叠加获审专项测试及对应 CMake 增量，实测三份 SHA-256 与隔离交审表及原实现摘要相符。修复版在集成基线的隔离副本叠加上表三份获审文件，逐份复算 SHA-256，主工作区与验证副本均相符。三份方案正文摘要与 F01 表一致。验收前 `tasks.md` 全文件 SHA-256 为 `8EA625167C570EDB6CAD7069B3AF40D23EAD8E716F4562B890BD8936AC8EFBC9`。

旧版各配置只构建 `motedeck_config_entity_allocation_tests`，以 `--gtest_filter=EntityKeyAllocation.<case>` 逐项直接启动并读取子进程退出码。两个 Debug 子进程均打印相应 `[ RUN ]` 行并由测试终止处理器退出。两份 Release 子进程各运行并通过一项，精确键值断言均通过。

| 旧版用例 | 注入索引 | Debug 原始退出码 | Release 原始退出码 | Release 分配数 / 命中数 |
| --- | ---: | ---: | ---: | ---: |
| `ParseOriginalPoint` | 2 | 14 | 0 | 1 / 0 |
| `ContainerOriginalPoint` | 0 | 14 | 0 | 0 / 0 |

修复版按 A 配置并执行 `cmake --build $build --config $mode --parallel 4 --verbose`。两配置分别运行 `ctest --test-dir $build -C $mode -N`，用 `-R` 分别执行 `config.`、`core.`、`buttons.`、`ui.`，随后执行全量 `--output-on-failure --no-tests=error`。另以 `-R '^config[.]EntityKeyAllocation[.]' --verbose --no-tests=error` 和 `-R '^config[.]EntityKey[.]' --output-on-failure --no-tests=error` 分别验收新增专项和原 B2。

| 验收 | Debug | Release |
| --- | --- | --- |
| AC-10 | `LegacyVectors`、`ExplicitProfile` 2/2。专项两个入口的无故障调用均得到精确键，改写输入后结果仍相等。 | 同样通过两项原用例及两个入口的精确值与输入寿命断言。 |
| AC-11 | 固定点解析分配 3 次、容器 1 次，各命中 1 次。无故障时各入口实测 4 次，逐点注入索引 0–3 各恰好命中 1 次，故障时均返回无文件槽的 `Validate/Capacity`。边界索引 4 各实测 4 次、零命中并成功。 | 固定点解析分配 2 次、索引 2 零命中并得到精确键。固定点容器分配 1 次、命中 1 次并返回无槽 `Validate/Capacity`。无故障时两入口各实测 2 次，索引 0–1 各恰好命中 1 次并返回同一容量错误。边界索引 2 各实测 2 次、零命中并成功。 |
| AC-12 | 首次分配待命时，3 个非法键返回无槽 `Validate/InvalidSelection`，3 个非法容器返回无槽 `Validate/InvalidContainer`。六项均为零分配、零命中。固定点、扫描与拒绝用例均保留原输入及先前结果，撤防后同进程立即重试成功。 | 同样通过 6 项零分配、零命中断言与各次原值保留及重试。 |
| AC-13 | 发现 107 项，实际 107/107。配置 50/50、专项 4/4，core 23/23、buttons 1/1、ui 1/1。各组及全量零跳过、零超时。 | 发现 107 项，实际 107/107。配置 50/50、专项 4/4，core 23/23、buttons 1/1、ui 1/1。各组及全量零跳过、零超时。关闭测试及 Release 对照见下文。 |

将两配置的 50 项配置测试逐项与源码测试表匹配，另在专用临时目录用 `ctest -R '^config[.]' --verbose --no-tests=error` 复跑，两轮均通过且临时目录残留 0。扫描两份详细输出与四份旧版子进程输出，合成标记、键、UUID 和配置原文命中均为 0。CMake 目标图、VS 生成目标和双配置实际链接命令表明只有专项测试目标编译替换分配的翻译单元，只有原配置测试与专项测试链接配置库。`dumpbin /dependents` 证实两种测试的 Qt 导入仅为对应配置的 Qt Core，原 core/按键目标及测试继续独立于 Qt。

以空构建目录将修复版配置为 `BUILD_TESTING=OFF`，Release 构建成功，`ctest -C Release -N` 发现 0 项。生成目标和产物中均无专项测试、GoogleTest 或替换分配的测试翻译单元。用同选项在紧邻交付基线 `5105d46` 构建 Release 对照，另与修复版打开测试的 Release 清单复核。`dumpbin /dependents` 逐个确认 DLL 导入表一致，`bin/Release` 新增文件 0，四个程序合计 875,008 字节，增量 0。两份翻译文件名称和长度也一致。基线及修复版四个入口链接均出现既有 `qtmain.pdb` 缺失警告 `LNK4099`，构建均成功。

| Release 文件 | `5105d46` 字节 | 修复后字节 | 差量 |
| --- | ---: | ---: | ---: |
| `MoteDeckWidget.exe` | 222,720 | 222,720 | 0 |
| `MoteDeckService.exe` | 218,112 | 218,112 | 0 |
| `MoteDeckReceiver.exe` | 217,088 | 217,088 | 0 |
| `MoteDeckWatchdog.exe` | 217,088 | 217,088 | 0 |
| `motedeck_config.lib`（独立库实测文件长度） | 3,682,640 | 3,684,824 | +2,184 |
| `motedeck_config_entity_allocation_tests.exe`（测试开启） | 无 | 327,168 | +327,168 |

原 C++ 基准 `3329a94` 的 Release 复现测试副本也产出 327,168 字节专项程序，DLL 导入清单与修复版相同。四个发布入口的链接清单均无配置库及专项测试。证据保存在独立目录 `.build/f05-8dbe1a/`，含四次旧版子进程退出记录、修复版双配置构建及 CTest、测试关闭发现、Release 文件与导入表以及目标图。F06 拆分交付与 012 A7 交接待执行。实机、实际系统资源耗尽和 Qt DLL 内部分配沿用各自范围。

### F06 · 拆分交付与 A7 交接

2026-12-27 · `/root/verify_012a` 核对主工作区两次连续提交及交接记录。F05 独立验收为 `PASS`。交付文档提交为 `bc9a62244e73acc047aecf5b25e7e5ffad7ec2c8`，仅改本目录 `spec.md`、`plan.md`、`tasks.md`。修复提交为 `6922fe44728850a7d6552d81334047c03f918708`，仅改客户端 `src/config/entity_key.cpp`、`tests/config/entity_key_allocation_tests.cpp` 和 `tests/CMakeLists.txt` 的专项测试目标。用 `git diff-tree` 核对文件范围，`git show --check` 均通过。修复提交三文件摘要与 F04 主工作区交审表相同，当前测试清单完整保留已提交前缀。

012 的 T02 记录确认接收 `6922fe4`。`/root/verify_012a` 在同一基准上的受审 012 候选复跑 A7，Debug 和 Release 均通过两个 007 入口的 Capacity 传播、旧候选失效和下一轮恢复。实际分配命中数及命令见 [012 A 的 T05](../012-device-discovery/tasks.md#a--t05-独立验收)。F06 已完成拆分交付和版本交接。
