# 015 · 设备页任务与验收记录

[需求](spec.md) · [方案](plan.md) · [002 T04d](../002-client-architecture/tasks.md)。第 1 版，仅交提前设计。各项独审、实施、独验均未执行。编号均为 015 局部编号。

## 交审信息与顺序

2026-12-27，原始设计 `t04d_design`。主工作树 `feature/client-architecture`，上游 `origin/feature/client-architecture`，基准 `cdeb765d68f3d0b263cb619fc6122c5227ced6ff`。本次仅新增 `specs/015-device-page/spec.md`、`specs/015-device-page/plan.md`、`specs/015-device-page/tasks.md`，三份最终 SHA-256 随交审清单提供。已有未提交内容均为外部输入。对照 v0.4.9 `5f85d98` 旧程序源码与测试，未运行旧程序或客户机。

设计输入的 SHA-256 前 12 位按各目录 `spec / plan / tasks` 排列，供区分并行工作树版本。后续验收记录追加本身不改变契约。

| 输入 | 设计读取版 | 证据范围 |
| --- | --- | --- |
| [001](../001-client-conventions/spec.md) | `B78B4C6FF770 / E6D60DB6BE80 / 145730F5F99D` | 通用规范 |
| [002](../002-client-architecture/tasks.md) | `368C9A6DE065 / E6959DC69CDA / DECB52985712` | 直接前置和阶段 |
| [005](../005-process-logging/tasks.md) | `8E3CD17623F0 / EE28DFC1E476 / 3CF09E72EFCE` | 诊断和导出结果 |
| [007](../007-config-compatibility/tasks.md) | `0730E4314C10 / 9E220E9D4007 / E05A2186BC25` | T03a 已验，合成配置兼容 |
| [008](../008-ui-resources/tasks.md) | `E3FB7AE97A88 / F04CBFBB5A75 / 08FCFDAD393F` | T04a 已验，通用资源 |
| [011](../011-widget-shell/tasks.md) | `BD0043D5EB2F / DC6A5360ED17 / D2CE5BFFCBB2` | T04b 设计版 3，A01 及 A01-I 有记录，未整体验收 |
| [012](../012-device-discovery/tasks.md) | `2A36FA54C6AC / E5AAD2E879B4 / CDBF11383BF5` | 候选与资格语义，不能当真实枚举 |
| [013](../013-settings-protocol/tasks.md) | `0B7E02B43403 / B85338359716 / 0DCEFB2C27A9` | 提案对照，不能当已具备 Settings 读写 |

按 [002 独立设计、审查与验证](../002-client-architecture/plan.md) 每项分五位不同人员。主代理仅调度管理，原始设计和另一位独立方案审查使用 `gpt-6.3-astra xhigh`。实施、全新代码审查、第三位独立验证使用不同的 `gpt-6.2-sol xhigh`。均默认速度，不启用 1.5 倍。任何角色不得兼任或自批。

- 每项 01 依赖本版三稿及所列接口，可提前审查，须交逐项意见。02 依赖本版 01 `PASS`、下列 P00 直接前置及各项列明的 04。03 仅在本项 02 完成后独审本版代码、测试、构建和清单。04 仅在本版 03 `PASS` 后独立执行。各模块的 01–04 均覆盖本模块列出的全部 AC、共同 AC-19、AC-20 和 V0。自查不能代替独验。
- 每轮记录日期、角色、代理、范围、提交号及未提交文件相对清单、内容摘要、审查结论和证据。结论限定 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。变更回到最早受影响环节，更新三稿、复现条件和验证用例，独立复审并重跑相关正常路径。上游接口变更先同步提供方与使用方规格，旧版结论不可移用。仅阻挡依赖该差异的任务。
- 02 的文件范围均相对 `apps/windows/motedeck-cpp/`。以下文件短名属于 `src/ui/device/`，另含本项最小 `device_page.*` 组装与 `device_presenter.*`、`device_ports.h` 适配、`src/CMakeLists.txt`、`tests/CMakeLists.txt`、`tests/ui/device/` 对应测试和替身。新文案和外观按需同步 `translations/motedeck_zh_CN.ts`、`resources/styles/` 三表。共享文件一次只由当前交付修改，其他项沿用已验版本。每个模块可单独装入测试宿主，未交付位置只留布局空间，测试工厂只装已交付模块。不得先造下一项行为、在正式程序显示半页或用演示开关旁路。
- 每项独验通过须有 V0、对应 V 项非空结果和逐 AC 证据，才能交其使用者。最后合并同版结果，完成全页 V12 后才可报告 T04d 替身范围。桌面、实机和后续系统接线另列，未做不得写通过。

## 前置实物和待决项

- [ ] P00 · AC-01 至 AC-20 · 实施前核 [002](../002-client-architecture/tasks.md) 的 T03a、T04b 已验交付及 T04a 资源版本。对照方案首表，核 007 实际值类型、011 A–F 同版证据、页面装配和销毁、锁、切页、品牌与挂载位置、008 翻译、主题、下拉和构建目标。交实际路径、摘要、差异及复审记录。T04b 仅有分项结果时不得进入任一 02。T04c/e/f、真实配置及设备接线不作为替身 UI 的额外前置。
- [ ] P01 · A、D、E、H，AC-01 至 AC-03、AC-08 至 AC-11、AC-14、AC-15 · 各相关项实施前分别核警告和页首几何、焦点边界、弹窗备注和空选择实际文字、独立生效标记和扩宽、换窗处置及主题访问口。记录旧版隔离对照和 C++ 交付差异。对未提供的公用接口先交联动方案，不得在页面暗改 008 或 011。
- [ ] P02 · C、J，AC-05、AC-07、AC-17 · 仅就“快速配置”阶段性禁用、求助正文处置核对用户决定。保留旧行为证据、批准的差异及对应中英验收样例，先修订受影响稿再实施。不得因两处未决耽搁独立页面设计或放开语音、提权和外发。

## 可独立交付的模块

### A · 页面、投影与窗口交互 · AC-01 至 AC-03

- [ ] A01 · 对照 011 的 D、E 和方案 A，逐项推演无选择、只读、失主、模态与焦点，核 V1。
- [ ] A02 · 依赖 P00、P01 的 A 项。交 `device_page.*`、`device_state.*`、`device_presenter.*`、`device_ports.h`、`device_overlay.*` 和 V1。自查宿主、空槽、页边界、锁与回调清理。
- [ ] A03 · 复查页工厂所有权、单一切页入口、身份及版本过滤、反馈与只读位置，核未越权操作测试。
- [ ] A04 · 独验 V1。设备页可挂载、焦点可返回、受限状态无新写入、失效无回调副作用后交后续。

### B · 主卡、照片和电量 · AC-04 至 AC-06

- [ ] B01 · 复核方案 B，逐项比对实际 PNG、原热点表、连接判定和电量显示，核 V2。
- [ ] B02 · 依赖 A04。交 `device_card.*`、`remote_photo.*`、`battery_gauge.*`、`resources/motedeck_remote.qrc` 和 V2。自查整图投影与裁切、状态、跨页电量。
- [ ] B03 · 独查嵌入原件、几何公式、实际颜色和不接受输入，核业务连接与系统观察分离。
- [ ] B04 · 独验 V2。15 项坐标、实际灰标、电量和连接状态均有证据才完成本项。

### C · 服务与检查 · AC-05、AC-07

- [ ] C01 · 对照 `bridgeActionVisible/Text`、停止弹层、快速配置真实目标和方案 C 的状态表，核 V3。
- [ ] C02 · 依赖 B04、P02 的 C 项。交 `service_tile.*`、主卡动作、停止确认、运行意图替身和 V3。配对刷新、求助只发给对应端口，D、J 分别接收。
- [ ] C03 · 核每态可见、可用和重复请求次数，确认停止不误成退出，旧忙锁和失效回包不放开语音。
- [ ] C04 · 独验 V3。主操作唯一、确认取消正确，零旁路启动、草稿提交和语音调用。

### D · 选择弹窗与列表 · AC-08、AC-09

- [ ] D01 · 对照 012 资格、007 冲突、008 下拉实物与旧弹窗探针，复核方案 D、V4，列明需要联审的实际接口。
- [ ] D02 · 依赖 B04、P01 的 D 项及所需 008 展示能力。交 `remote_choices.*`、`remote_dialog.*`、`remote_picker.*` 和 V4。明确选择只向可替换接收者交合格目标，无切换实现。
- [ ] D03 · 核键与行号分离、轮次和基准、短标签、勾与高亮、失败和关闭后行为。复核 008 普通列表回归。
- [ ] D04 · 独验 V4。刷新、重排、消失重现、失败重试和长名均可复现，未确认零写入。

### E · 首选和切换 · AC-10、AC-11

- [ ] E01 · 按方案 E 对照旧切换流程、011 换窗、010/013 结果边界和 V5，审查首选、停收及退出交叉。
- [ ] E02 · 依赖 D04、P01 的 E 项。交 `remote_switch.*`、弹窗反馈、宿主选择续显意图和 V5 的清理、保存与重装替身。自查未清理时无发布。
- [ ] E03 · 核无第二确认、旧稿不跨实体、清理先于保存、业务结果与重读分离、一次处置和失效回包。
- [ ] E04 · 独验 V5。交有序事件、失败后状态、停收不自启和 A→B→A 的新旧窗归属证据。

### F · 通用设置 · AC-12

- [ ] F01 · 按方案 F、V6 核三开关与重试链接、登录启动归属、默认与已存值、反馈和只读外观。
- [ ] F02 · 依赖 A04。交 `desktop_controls.*`、`compact_switch.*`、`desktop_edits.*` 和 V6 的单项结果替身。单独提供 F 的提交与回读核验，不依赖实物切换。
- [ ] F03 · 核设置动作与预览分离、字段方向、单项保存、旧稿不套新版本和只读下原控制器拒绝。
- [ ] F04 · 独验 V6。每项只有一次明确意图，失败无值串改，登录与自动运行互不影响。

### G · 品牌 · AC-13

- [ ] G01 · 对照方案 G、011 品牌接口与 V7，核两页打开、当前图与按键稿焦点。
- [ ] G02 · 依赖 F04。交 `brand_dialog.*`、品牌请求及已确认回写和 V7，复用 011 原图。
- [ ] G03 · 核两行次序、图标来源、关闭时机、同值和失败不误换，及主题变化的联动。
- [ ] G04 · 独验 V7。两页和两种图标四组明暗结果一致，替身写入与回调均能定位。

### H · 外观选择与本地写回 · AC-14、AC-15

- [ ] H01 · 对照方案 H、008、011 读取路径，复核 V8 和任务回收，确认唯一主题访问与写入权限边界。
- [ ] H02 · 依赖 A04、P01 的 H 项及所需 011 访问口。交 `appearance_chips.*`、`appearance_writer.*`、`src/platform/windows/ui/appearance_update.*` 与 V8。自查临时根真实保存、同值及失败。
- [ ] H03 · 独查后台归属、目标定位、最小改写、回滚前验证、连续选择和入口零副作用。
- [ ] H04 · 独验 V8。实际重读、失败降级、最后意图、资源回收和工作目录隔离均有证据。

### I · 诊断与导出 · AC-16

- [ ] I01 · 按方案 I、005 返回范围与 V9 核日志开关、唯一导出入口、文件选择和关闭时机。
- [ ] I02 · 依赖 F04。交 `diagnostic_row.*`、选择及导出替身、查看帮助意图和 V9。
- [ ] I03 · 独查结果映射、单飞、取消和还焦，核未触碰实际路径、日志、ZIP 或系统选择器。
- [ ] I04 · 独验 V9。关闭详细诊断和只读场景仍可操作，过期结果不触控件。

### J · 帮助与关于 · AC-17

- [ ] J01 · 按方案 J、V10 核显隐、正文安全边界、关于四入口、原归属及固定外部目标。
- [ ] J02 · 依赖 A04、P02 的 J 项。交 `assistance_dialogs.*`、关于所需原 PNG 资源登记、复制和链接意图替身、V10。未接 C、I 前以等价入口事件独验。
- [ ] J03 · 独查实际模板与确认措辞、只读和复制动作、品牌、归属及禁止出站行为。
- [ ] J04 · 独验 V10。点击一次交付一次，复制反馈可恢复，链接失败可继续使用，输出无原文。

### K · 检查更新 · AC-18

- [ ] K01 · 按方案 K 和 V11 推演瓦片、主窗口更新弹层、手动与静默、下载及取消各态。
- [ ] K02 · 依赖 A04。交 `update_dialog.*`、更新按钮、进度投影和 V11。关于入口由 J 响应，单测仅记意图。
- [ ] K03 · 独查模态锁、过期更新、受控图文来源、外部动作边界和关闭还焦。
- [ ] K04 · 独验 V11。主动状态与静默状态分开，禁止重入和实际网络、下载、安装。

### L · 同版页面组装和对照 · AC-01 至 AC-20

- [ ] L01 · 按方案 A–K 的交界和 V12 核整页装配、当前焦点、请求唯一性与证据分界。
- [ ] L02 · 依赖 A04 至 K04。限设备页工厂、对应页面接线、`tests/ui/device/` 全页合成宿主与用例及最小目标登记。将 C 的刷新交 D、选择交 E、帮助与关于交 J，接通 F–I 和 K。复用 011 同版装配，无新生产入口或第二套页面。
- [ ] L03 · 独审实际接线与同版清单，核模块间锁、焦点、重装、翻译和退出，逐项确认没有用替身替换被验的控件。
- [ ] L04 · 独验 V0、V1–V12，核所有原专项和全页对照并回填逐 AC 结果。首次验收只报告 T04d 状态替身界面与临时根外观结果。

## 验证方法

### V0 · 各项通用

- 在仓库根核 `git status --short --branch`、`git branch -vv`、交审清单、版本和实际 SHA-256。采用 [011 V0 命令](../011-widget-shell/tasks.md)相同的 VS 2022 v143、x64、Qt 5.13.2 MSVC、CMake 3.24.2 与本地 GoogleTest v1.14.0 归档。每轮每语言全新目录，不复用 011 目录。`$item` 为本模块字母，`$suite` 为下表前缀，不照搬 011 的套件字典。保留 011 的 Qt 插件环境及 008 部署规则。`MOTEDECK_DEFAULT_LANGUAGE` 中文省略，英文设 `en`。以下为独验时逐轮执行的命令模板，`$build` 为本次隔离构建树、`$mode` 分别为 Debug、Release。
- 先用 `$archive = (Resolve-Path -LiteralPath packages/googletest-v1.14.0.tar.gz).Path` 取得归档路径。配置时执行 `cmake -S . -B $build -G 'Visual Studio 17 2022' -A x64 -T v143 "-DCMAKE_PREFIX_PATH=$env:QT5_ROOT" -DBUILD_TESTING=ON "-DMOTEDECK_GTEST_ARCHIVE=$archive"`。英文另附 `-DMOTEDECK_DEFAULT_LANGUAGE=en`。实施补词时独立执行 `cmake --build $build --config Debug --target motedeck_update_translations` 后补译交审，独验和普通构建不得执行维护目标。
- 每个组合依次 `cmake --build $build --config $mode --parallel`、`cmake --build $build --config $mode --target motedeck_check_translations`、`ctest --test-dir $build -C $mode -N`、`ctest --test-dir $build -C $mode -R "^ui[.]$suite[.]" --output-on-failure --no-tests=error`、`ctest --test-dir $build -C $mode --output-on-failure --no-tests=error`。逐条记录退出码，确认本项、已交付专项和全量非空，禁止以零发现、跳过、超时或其他项失败作通过。L 另以 `-R '^ui[.]Device'` 复查 12 组。原 011、008、009 的 UI、资源及隔离入口随全量回归。
- 核生成与部署的 QM、普通构建前后 TS 的 SHA-256 和修改时间、`git diff --check` 以及未跟踪文件。按同语言同工具前置比较 Release 程序、静态库、共享译本和嵌入资源增量，PDB 与工具单列。核链接和 `dumpbin /dependents`。正式无测试开关，后台无 GUI，常规发现不触发桌面、硬件或旧程序。关闭测试时不附带测试宿主。
- 使用 011 独立 Widget 会话、008 真实翻译和主题控制器、GoogleTest。`QApplication` 前设 offscreen，初始用相同逻辑 DPI 和字体，记录 DPR、区域和生效主题。中文、英文、受控缺译回退各验证已交付控件，跟随浅、跟随深、固定浅、固定深核初建、切换、后建弹层。实际发鼠标与键盘事件，记录焦点顺序、控件矩形、绘制结果、动作计数和受限诊断。异步事件由替身按指定顺序投递，动画与计时用受控进度，不靠固定等待判成功。
- 旧依据为 [test_remote_selection.py](../../apps/windows/motedeck/tests/test_remote_selection.py) 的控制器和 QML 探针、[test_qt_settings_app.py](../../apps/windows/motedeck/tests/test_qt_settings_app.py) 的设备、界面和桌面测试、[test_log_export.py](../../apps/windows/motedeck/tests/test_log_export.py) 的结果分类。旧测试中有小米数据与陈旧方法名，逐项取实际断言，换成两个合成 Chromecast 实体。不能把旧设备截图、测试名或代码静态匹配当成新界面已运行。

### 专项与用例

每行列 GoogleTest 套件和须独立发现的用例名。V1–V11 在各项交付时只验已交付模块，V12 使用同一真实设备页，不需为单项提前接入后续模块。

| 编号与套件 | 用例和操作 | 必须留证的结果 |
| --- | --- | --- |
| V1 · `DevicePage` | `MountAndFocus`、`ReadOnlyAndEpoch`、`ModalFeedback`。完整、空选择、Preview 缺桌面、None、保存忙、退出、只读交替。同页返回、旧代通知、父级销毁，消息悬停及 5 秒前后。 | 设备先建、占位按键稿不变。标题和分区尺寸、警告层次、可用焦点、锁叠加与解除、普通和错误提示符合 A。旧代零动作。 |
| V2 · `DeviceCard` | `StatePrecedence`、`PhotoAndMic`、`Gauge`。独立核原 PNG 453 × 1443、SHA-256 前 12 位 `72F0350E9CAF` 和 15 组数。检卡片相对中心、渐隐和上下侧键。依次送未选、停收、启动中扫描已配对、运行未连接、实连、断联。送缺值、−1、0、20、21、59、100、101、撤回及旧会话值。 | 卡高 132，整图高 230。按卡内公式，中心差不超最终栅格取整误差，灰标在裁切内可辨，输入不触发任何操作。只有有效业务连接变绿，电量底环、弧角、颜色、文字与隐藏都可观测。 |
| V3 · `DeviceService` | `CheckAndBluetooth`、`ServiceActions`、`StopDecision`、`NoVoice`。按 C 表逐态点击并双击，含 retry_wait、waiting_for_device 且普通键就绪与未就绪、connecting、已连接、建议重启。停止确认后模拟过期，取消后重开。 | 原 `test_waiting_current_bridge_exposes_immediate_reconnect` 与 `test_connecting_current_bridge_does_not_expose_immediate_reconnect` 的差别保持。两个刷新意图各一次，未选提示，启动不保存，停止不退出。无录音、提权或其他页快捷打开。 |
| V4 · `DeviceChoices` | `OpenAndBrowse`、`PendingIdentity`、`Eligibility`、`RefreshDismissal`、`LongLabels`。无选择、唯一合格行、两个同名实体、6/8/64 位消歧、当前缺失、128 行另加缺失项。确认 A 后浏览 B，替身更换顺序、刷新失败、B 消失再重现、关层再开。 | 唯一项也不自动选。空索引、显示文字、待选键、生效勾和高亮分别断言。键盘确认列表不等于使用。冲突和未确认分开，失败保留副本但整表不可确认。旧轮次、错基准、过量和关闭后无误选。 |
| V5 · `DeviceSwitch` | `FirstAndSame`、`SwitchOrder`、`DraftGuard`、`FailureAndUnknown`、`Rebind`。首选、同键、停收换机、运行换机。编辑未处理、清理失败、退出先后、回滚、失联、已提交但只读、重读不一致、旧窗回调、新窗装配失败。 | 记录请求、清理确认、保存、回读和续显顺序。脏稿、停止未确认不得发布。停收不自启，未确认不重试、不误报保留或同步。A→B→A 只操作最新代，旧稿隔离。 |
| V6 · `DeviceDesktop` | `IndependentStartup`、`CloseMapping`、`SingleFieldResult`、`RetryMapping`。沿用 `test_desktop_behavior_changes_are_persisted_immediately` 与 `test_launch_at_login_uses_the_scoped_windows_owner`。点、拖、键盘改变和程序更新，含只读、失败与结果未知。 | 登录意图与配置意图区分，每次只有明确字段，缺省未编辑零写，关窗方向正确。重试仅原映射，无草稿、其他字段或外部状态泄漏。 |
| V7 · `DeviceBrand` | `BothPages`、`ConfirmedIcon`。两页开层，选同值、另一值、Esc、只读、提交失败、迟到、主题往返。 | 420 宽、两行次序、预览与对勾正确，点击即关，成功重读前保留原图。按键稿选区和焦点恢复。 |
| V8 · `DeviceAppearance` | `ModesAndReopen`、`IniPreservation`、`FailureRecovery`、`LastRequest`。临时根中依次缺目录、缺键、Qt 写入的三值、带 BOM 与未知节、非法值、外改和拒绝。分步模拟样式失败、写失败、无法确认回读或回滚。连续 0→2→1，中途停窗。 | 逐字节核仅目标变化，未变不写。新会话用 011 真实读取核首帧，系统变色不写。失败保持可确认值，无法归属不覆盖。无旧任务覆盖新意图或 GUI 线程阻塞。 |
| V9 · `DeviceLogs` | `DetailedAndLocation`、`ChooseAndRestore`、`ExportOutcomes`。详细开关关、只读、目录三态、取消、非法选择、连续点击、导出所有终态、退出和迟到。 | 唯一入口，忙时按钮及焦点按 I。导出计数只算日志成员，部分完成单列。状态和错误分开，关闭后无成功反馈。替身无真实文件、日志或目录操作。 |
| V10 · `DeviceHelp` | `StuckAndCopy`、`AboutLinks`。按 C 显隐，复制成功、失败、再次点击和关层，切换两种图标，按序激活四行与帮助。 | 2 秒反馈不串层，求助内容、身份和路径不进输出。归属完整，外部意图各一次，无自动出站。 |
| V11 · `DeviceUpdate` | `ManualAndSilent`、`DownloadStates`、`CancelAndLate`。按 K 表逐项投递，附长说明、合成配图、无图、错误、取消、旧进度和已下载但缺失。 | 用户查看不重复检查。静默无弹层，下载忙锁正确，进度及按钮条件与原版相符。无网络、写文件或执行操作。 |
| V12 · `DeviceJourney` | `ChooseSwitchReturn`、`FullPageStates`、`PrivacyAndOwnership`。执行下列整页路径，并用固定的阳性标记验证输出捕获。 | 同一真实页面和弹层通过全部可见路径，失主后无重复发送。日志、标准流、失败断言与保留证据无敏感合成值。 |

### V12 · 整页路径与证据分界

1. 在隔离旧版的合成 Chromecast 状态下核对未选、已选停收、运行未连、已连且有电量、只读、选择弹窗和品牌。旧版只作基准，禁止接现用配置、托盘、蓝牙或自动更新。可用同版本已核实的隔离截图及操作记录。无对照时逐项标待核，不能拿其他机型或单纯环境变量声明已隔离。
2. 新旧使用相同逻辑 DPI、主题和合成状态。逐页测量标题、行列、主卡、按钮、照片、警告与弹层，记录颜色、字体、坐标、焦点和遮挡。中文以旧版为准，英文核实语义、可读性和同路径。原位禁用差异单列。保留脱敏对照结果和差异处置，不保留设备短标或真实用户画面。
3. 未选启动提示 → 打开选择 → 选 A 并确认 → 仍停留在选择层 → 关闭 → 模拟启动、连接和电量 → 选 B 暂不使用 → 刷新失败、恢复 → 带未处理编辑尝试切换被拒 → 显式处理由替身确认后再点使用 → 旧业务停止、重读 B、新窗口续显 → 停收后切回 A 不自动启动。
4. 依次核开关、外观及登录独立，切页开品牌后按键稿不变，打开日志位置、取消和完成导出，关于、求助及更新状态。两语言下逐一尝试点击灰色区域、正反向 Tab、空格、快捷键、无障碍和旧页恢复，检查无语音入口激活、无草稿副作用。换代后补送旧操作结果，不抢焦、不重复写、不自行关闭。
5. 常规 CTest 只在隔离离屏环境验证。独立 Windows 桌面、正式 Widget 与 Service、原生托盘、Windows 登录项、真实设置与日志操作、接收、真实按键和遥控器单列交接。只能按对应任务的实际证据填写。

## 验收记录

每行执行时补日期、实际版本、命令或操作、环境、专项及全量数目、脱敏证据、未通过原因和复验。独立方案审查、代码审查、独立验证各自记录，不互相代签。

| 模块 | 方案独审 | 代码独审 | 独立验证 | 结果 |
| --- | --- | --- | --- | --- |
| A | A01 | A03 | A04 · V1 | 待执行 |
| B | B01 | B03 | B04 · V2 | 待执行 |
| C | C01 | C03 | C04 · V3 | 待执行 |
| D | D01 | D03 | D04 · V4 | 待执行 |
| E | E01 | E03 | E04 · V5 | 待执行 |
| F | F01 | F03 | F04 · V6 | 待执行 |
| G | G01 | G03 | G04 · V7 | 待执行 |
| H | H01 | H03 | H04 · V8 | 待执行 |
| I | I01 | I03 | I04 · V9 | 待执行 |
| J | J01 | J03 | J04 · V10 | 待执行 |
| K | K01 | K03 | K04 · V11 | 待执行 |
| L | L01 | L03 | L04 · V12 及全部专项 | 待执行 |

| 验收 | 主要证据 | 第一阶段实际结果 |
| --- | --- | --- |
| AC-01 | V1 MountAndFocus、V12 | 待验证 |
| AC-02 | V1 ReadOnlyAndEpoch、V12 | 待验证 |
| AC-03 | V1 ModalFeedback、V12 | 待验证 |
| AC-04 | V2 StatePrecedence | 待验证 |
| AC-05 | V2 PhotoAndMic、V3 NoVoice、V12 | 待验证 |
| AC-06 | V2 Gauge | 待验证 |
| AC-07 | V3 CheckAndBluetooth、ServiceActions、StopDecision | 待验证 |
| AC-08 | V4 OpenAndBrowse、Eligibility | 待验证 |
| AC-09 | V4 PendingIdentity、RefreshDismissal、LongLabels | 待验证 |
| AC-10 | V5 FirstAndSame、SwitchOrder、DraftGuard | 待验证 |
| AC-11 | V5 FailureAndUnknown、Rebind、V12 | 待验证 |
| AC-12 | V6 全组 | 待验证 |
| AC-13 | V7 全组 | 待验证 |
| AC-14 | V8 ModesAndReopen、LastRequest | 待验证 |
| AC-15 | V8 IniPreservation、FailureRecovery、LastRequest | 待验证 |
| AC-16 | V9 全组 | 待验证 |
| AC-17 | V10 全组 | 待验证 |
| AC-18 | V11 全组 | 待验证 |
| AC-19 | 各项 V0、V12 FullPageStates、PrivacyAndOwnership | 待验证 |
| AC-20 | 各项 V0、L04 同版集成回归 | 待验证 |

**未覆盖的真实路径。** [002](../002-client-architecture/tasks.md) T04c、T04e/f、T05c 与 T11 的桌面、托盘、草稿和原生操作待实测。T03b、013 对应真实配置读写和 005 实际诊断导出待接线验证。T05a–c 与 T11 的实机选择、启停、重连、输入清理和电量待实测，按两种候选名、修订和多实体分别记录。旧程序与新程序不共写同一目录。第二阶段边界回归、第三阶段语音启用和正式发布核验另按 001、002 执行。
