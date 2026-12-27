# 012 · 设备发现实施方案

对应[需求](spec.md)和[任务及验收记录](tasks.md)。下文接口为拟交付的 C++17 进程内契约，代码路径相对 `apps/windows/motedeck-cpp/`。A、B、C 的独立交付边界见第 7 节。任何一项均不接入程序入口。

## 1. 调用方和数据边界

| 调用目的 | 本次交付 | 调用方仍需核对 |
| --- | --- | --- |
| Service 刷新配对表 | A 的 `device::Catalog` 使用 B 的 `PairedSource`。成功返回只读 `CatalogView`。失败时返回状态和最后一次成功的展示副本。 | T04d 承接原对话框和标签。T05c 仅在当前 Service 的请求、连接、配置及编辑归属仍匹配时使用该轮。 |
| Service 核对候选 | `Catalog::checkChoice(round, profileId, key)` 证明该行仍在当前成功表中。只在进程内即时使用。 | T05c 对 Select 先核对本轮目标，再沿用 007 的登记归属检查和 T03b 的事务步骤。授权前再次核对同一轮和目标。Remove 不要求在线。 |
| Receiver 准备核对已选实体 | C 的 `inspectSelected` 在本进程内用 B 重取配对表，按 A 的已选规则复核后再枚举 HID。返回具有明确归属的一组本地接口。 | T05b 必须持有当前有效绑定，在打开、重开或换源前重查并复核实际源、描述和唯一集合。未确认时暂停。T05c 单独管理连接及重试。 |

按 [002 的进程职责](../002-client-architecture/plan.md)和 [006 的绑定约定](../006-local-ipc/plan.md)，只由调用方从合法上下文取得目标。不能把扫描代次当成配置版本、接收会话、认证凭据或通道序号。不能把扫描结果当作 `Bound`、清理确认、保存确认或启动命令。没有新增线上数据类型。服务端看到的 `EntityKey` 及内部轮次不直接充当 Settings 消息，接口路径只在 Receiver 本地的 Windows 适配内使用。独立实机检查程序充当本地只读调用者。

本步不链接配置事务。对接[事务的选择裁决](../010-config-transactions/plan.md)时，在进入受限的授权等待前就完成用户刷新和候选查询，裁决中仅复核现有轮次。T05c 把轮次、目标和请求一一绑定，发布前失效须撤回未生效许可。检查成功后仍可能出现异步硬件变化，只在下次重新枚举时确认。配置拒绝、清理失败、停收状态均不能由本层覆盖。

## 2. A · 配对表和已选实体的两种判断

### 值类型和输入

`src/device/discovery/` 使用 `motedeck::device`。公开头使用标准库与 [007](../007-config-compatibility/plan.md) 的 `config/entity_key.h`。不引入 WinRT、Qt GUI、IPC 或诊断实现。所有异步结果拥有数据，不借用调用者的视图。工厂不接受路径、蓝牙地址或待探测的任意名称。

| 类型或接口 | 具体契约 |
| --- | --- |
| `PairedSource::read(control)` | 工作线程同步接口。一次返回完整的 `PairedBatch` 或 `Failure`，不向调用方逐行发布。A 使用替身，B 实现实际适配。 |
| `PairedRecord` | 仅限工作线程。含配对布尔、可缺的容器 UUID 文本、两个 `NameClass` 值（candidate、selected，取值均为 Chromecast、GoogleTV、Blank、Other）、`Link`（Connected、Disconnected、Unknown）和当轮端点分组号及 BLE 标志。分组号只在本批内按端点 ID 精确相等分配，0 表示缺 ID。无地址、端点 ID 原文、HID 路径或原始名称。 |
| `classifyName(u16string_view)` | B 将带长度的 Windows 名称交给 A 的纯函数。按下述两种旧版规则分别返回分类。缺名等同空串。 |
| `CatalogView` | 阶段 `Never / Refreshing / Ready / Failed / Cancelled / Closed`、可空的 `Failure`、只读有序候选和仅 Ready 持有的 `Round`。每行仅含 `EntityKey`、固定档案、两种名称的出现位和连接观察值。不可外部构造有效 Round。 |
| `checkChoice` | 成功只返回 `Eligible`，失败返回原因。每次复核调用者传入的完整键、档案和轮次，不能依据可修改行、下标或短标签。 |
| `matchSelected(batch, profileId, key)` | 在已明确选定目标的前提下，给 B 的实机复核和 C 的接口核对返回 `SelectedObservation{key, nameMask, link, endpointCount}` 或 `Failure`。没有反向生成候选或可复用授权的接口。 |

**名称。** 沿用 [identity.normalize_name](../../apps/windows/motedeck/src/motedeck/identity.py) 和 [007 的字符约定](../007-config-compatibility/plan.md)。两端空白为 U+0009–000D、001C–0020、0085、00A0、1680、2000–200A、2028、2029、202F、205F、3000。先去两端空白，空串记 Blank。沿用 007 对照的 UCD 15.0.0。候选按 `strip().lower()`，只需将 A–Z 转小写，两名称均无字母 k。已选复核按 [旧版 _candidate_records](../../apps/windows/motedeck/src/motedeck/chromecast_device_windows.py) 的 `strip().casefold()`。除 A–Z 外，为命中这两个固定词，另将 U+017F 转为 s、U+FB05 和 U+FB06 均展开为 st。其他非 ASCII 映射无法组成这两个完整名称。逐码元与两个常量比较，折叠后必须完整相等，不需要引入新的字符表或引用 007 私有实现。两条路径对内嵌零、孤立代理项、全宽字符、内部多余空白均判 Other，不按零截断，不做规范化。以 `Chromecaſt Remote` 为例，候选为 Other，已选为 Chromecast。原名称不外传。

**身份。** 档案先精确比较 `motedeck::kRemoteProfileId`。外部目标即使包在可公开构造的 `config::EntityKey` 中，也用 `parseEntityKey(key.text)` 验证，拒绝旧模拟键（[007 B2](../007-config-compatibility/tasks.md) 的固定值）。从 Windows 来的两类容器都转为分组 UUID 文本，再调用 `entityKeyFromContainer`。不得自行重算摘要、改用 GUID 的内存字节或把接口字符串当容器。以规范化的 16 字节 UUID 值核实容器相等，跨源还须核对完整实体键。若同一键在本轮对应不同容器，按身份冲突处理。仅在当前工作内保留 UUID，完成前释放。007 返回 `Capacity` 整轮失败。非法键和档案在查询前拒绝。

### 配对候选

1. 仅处理已配对记录。容器属性缺失、错型或 007 判定非法（含整数 0、1）跳过该行。配对查询失败与成功返回缺少容器属性分别处理。与旧版一致，列表不要求端点 ID、在线、单蓝牙适配器、HID 或已知修订。单条支持记录不自动选择。
2. 以下检查只看已配对且有有效容器的行。先核对总量，再核对端点与容器，最后判断档案。相同非零端点号不得指向不同容器，即使一行名称不支持也返回 `Match/IdentityConflict`。号为 0 不参与端点判重和矛盾检查。相同非零端点号、同一容器下，BLE 标志不一致或**按本路径**的名称大类（支持、Blank、Other 三类）不一致也属 IdentityConflict。两个支持名算同类，合并两位名称、连接状态，只计一个端点。所有冲突均拒绝整批，撤销旧资格，不能保留先到的行。
3. 对每个有效容器用 candidate 分类。两个候选名均为同一目标档案，合并名称位。Blank 和 Other 同属无档案。两类同时落在一个容器，整轮 `ProfileConflict`，不依顺序选胜者。其他名称不分类为旧机型，无须移植它们之间的冲突判定。不支持项只参与去重、冲突与容量检查。
4. 全部不同有效容器超过 128 个为 `Capacity`，重复记录不另占名额。先检查总量，再检查归类冲突。成功表只发布目标档案行，按完整小写实体键字典升序。各行仅在所合并记录全为真或全为假时给出相应连接状态，其余为 Unknown。
5. `checkChoice` 依次检查档案、目标键、当前阶段及轮次对象、完整键在表中的存在性，错误依次为 `InvalidProfile / InvalidKey / Stale / NotFound`。同一表允许核对多个不同目标，不签发可跨刷新复用的许可。已登记列表不能补足本次缺失。成功候选也可能与旧档案冲突。007 的 `SnapshotView.available` 只含可用登记，不能推断某个缺失项从未登记。T04d、T05c 在给出 `canUse` 前必须从 Service 取得当前轮次、当前基准的明确无冲突事实。由 Service 依据 007 当前快照对目标作只读 `prepare`（匹配 `expectedActive` 的单独 Select 批次），只在 Prepared 或 NoChange 时确认该条件，舍弃预检候选，不建事务。同键异档案为 `Settings/Merge/ProfileMismatch`。其他错误或未取得事实保持不可用，不显示为已证实冲突。保存仍由 T03b 独立核查，012 不实现界面或配置预检。

按[旧版控制器](../../apps/windows/motedeck/src/motedeck/qt_settings_controller.py)，调用方保留已存当前项、有效标记和独立待选键。缺失项只显示，刷新未完成或失败时全表不可确认。候选短标签使用当前可见和已存的键作比较，从前 6 位开始冲突时每次加 2 位至 64 位，标签只在原界面展示。该交互及“设备信息不一致”等翻译由 T04d 和接线项验收。

### 已选实体

沿用[旧版已选记录的过滤次序](../../apps/windows/motedeck/src/motedeck/chromecast_device_windows.py)。首次选择、切换目标仍须经过上面的配对候选检查。以下判断仅限已经明确选定且来源经调用方核准的完整键，不向弹窗提供行。

1. 在**新取**的批次中，跳过未配对和不可辨认行。保留指定容器内有端点 ID 的记录。无该容器为 `NotFound`，有该容器但均无 ID 为 `Unconfirmed`。不套用候选列表的展示容量或其他容器的名称冲突。
2. 只对出现在目标容器内的非零端点号执行上文第 2 条的一致性检查。核对其跨容器归属时必须看整批有效行。名称按 selected 的大类和出现位判断。合法双别名合并，与另一条路径一样不将它们判为矛盾。先检查冲突，再按端点合并连接观察。同一容器有多个 ID 不构成多台。
3. 若有 BLE 标志，只取带此标志的记录，否则沿用该容器全部有效记录。再排除 Other，剩余两种合法名及 Blank 均可使用。其他派生名不能掩盖同一容器中的无名记录。若全部被排除为 `Unconfirmed`。不因 BLE 记录名称有误改用已被排除的经典蓝牙记录。汇总剩余记录的数量、名称位和三态连接值。仅 Blank 不能被实机验收记成特定别名。
4. 此结果只证明配对记录归属。离线或连接未知不凭此断定 HID 能否工作。C 可以继续只读核对系统节点。业务是否在线由 T05c 核对，能否接收由 T05b 判断。

## 3. A · 请求、取消、超时和释放

采用一个所有者一个在途槽的 `QuerySlot<Result>`。A 的 Catalog 使用候选结果，B 的单次已选复核和 C 的接口检查复用相同机制。注入单调 `Clock` 和 `Worker`。默认使用 `steady_clock`、单个可回收的 C++ 工作线程、条件变量和具名任务函数。角色所有者串行调用非等待接口，工作线程不引用窗口、不回调所有者。测试替身可手工推进时钟、启动、阻塞和完成任务。

**所有权。** 每个槽只允许一名控制者串行调用 start、poll、cancel、close，另一个清理线程只能在收到 close 已执行的信号后调用 waitClosed。任务按值持有源、控制状态和只读请求。控制块、完成槽、展示指针、失败值、清理位从构造起即有固定存储。接受刷新先撤销 Round，保留上次成功行作为展示副本，阶段为 Refreshing。每轮先分配其私有 Round 和工作材料。结果及所有变长结构在工作线程先完整构造。锁内仅交换预置的智能指针、移动不可抛出的句柄或写固定值，使用 `noexcept` 和静态断言核对。分配失败按第 6 节返回 Capacity，无部分行。最后一次释放和可能阻塞的析构放在锁外。只有本轮 poll 消费成功时才同时发布行、Round 及 Ready。Round 比较所属实例和私有对象身份，旧对象仍被持有时不得复用。

**时间。** 从受理时按[旧扫描上限](../../apps/windows/motedeck/src/motedeck/windows_diagnostics.py)加 10 秒，取与可选调用方绝对期限的较早值。C 的 BLE 和 HID 共享一个期限。工作线程、poll、cancel、close 在同一短锁内采样单调钟，仅在尚无终态时决定。优先级依次为到期（含等号）→ 撤销 → 工作结果。到期为 `Request/Timeout`，撤销为 `Request/Cancelled`。不回写已结算状态。工作线程正常先释放全部系统对象再结算。到期或撤销可先结算。工作线程检测到到期须主动结算再开始取消系统操作。工作线程的迟到负载一律丢弃，但必须交代清理结果。

**状态与返回。** start 包含 `startRefresh` 和 `startSelected`。所有操作一并返回当前清理快照。失败终态含固定 step、reason 及可选系统码。start 失败报告本次错误，保留上次工作清理快照。下表的 Done 表示尚未消费的一份终态，含 Success 或 Failure。Consumed 表示终态已交付或作废但工作尚未收尾。即便工作已经收尾，Done 也要等控制者消费。先检查关闭，再判断已生效的清理封锁，再检查忙态。控制者取完结果后如已收尾且清理无误，直接回 Idle。

| 槽状态 | start | poll | cancel | close |
| --- | --- | --- | --- | --- |
| Idle | 校验并尝试启动 | Idle | NoRequest | Closing(NoRequest) |
| Pending | Busy | 未到期 Pending。到期结算并交付一次 Failure | 到期则 Retired(Timeout)，否则 Retired(Cancelled) | Closing 包含同一撤回结果 |
| Done | Busy | 交付一次 Success 和负载或 Failure 和首错 | 成功为 Retired(Success)，失败为 Retired(原 Failure)，均无成功负载 | Closing 包含同一撤回结果 |
| Consumed | Busy | Draining | AlreadyConsumed | Closing(AlreadyConsumed) |
| Sealed · 清理失败且无未消费终态 | CleanupFailed | Sealed | NoRequest | Closing(NoRequest) |
| Closing 或 Closed | Closed | Closed | Closed | AlreadyClosing 或 AlreadyClosed |

- Idle 先检查档案和目标键，非法则返回 InvalidProfile、InvalidKey，保留当前视图。可受理时先撤销刷新资格，依次核对期限计算、分配和启动。溢出或分配失败、已到期或创建工作线程失败，直接返回 Capacity、Timeout 或 StartFailed，视图为 Failed，无 poll 结果，槽为 Idle。成功交接返回 Started。Busy 和 Closed 均不改当前任务。
- poll 交付失败刷新时，展示副本仍在，视图为 Failed。成功空表清除展示行。已选查询不进入 Catalog。cancel 总是撤销已发布的 Ready 资格。撤回成功或首次主动取消时保留展示副本，视图改 Cancelled。撤回已失败的请求时保留其首错与 Failed，包含 Timeout。NoRequest 只将 Ready 改为 Cancelled，其他阶段和重复调用不变。AlreadyConsumed 无重复结果。Retired 只返回固定大小的原结算摘要，标记已消费，之后不能 poll 出负载。close 使视图 Closed，清空副本，停止受理，通知工作线程收尾并结束。它不等待。
- 清理快照为 None、Pending、Confirmed 或 Unconfirmed，另有固定 `cleanupFailed` 位和可选的首个清理错误。工作线程最后在同一锁登记清理结果并标记本地工作结束。Pending 清理中不能复用。发生 Cancel 异常但仍在等待系统终态时，只锁存清理错误，工作线程完成本地收尾后才将 Unconfirmed 和封锁状态一起发布。若系统终态或释放未确认，清理为 Unconfirmed，实例永久封锁。Done 尚待消费时仍须允许一次 poll 或撤回，附清理错误，start 从发现清理失败起即返回 CleanupFailed。消费后转 Sealed。若清理错误迟于消费，原首错和已交付值不改，后续 poll 返回 Sealed 和清理快照，close 与 waitClosed 也可见，不生成第二次失败。清理成功则消耗完毕后可复用。空闲时保留最近快照至下次受理。
- `waitClosed` 在 close 前返回 NotClosing，不等待。close 后由清理线程等待本地工作结束、执行一次 join，返回 ClosedConfirmed 或 ClosedUnconfirmed 和清理快照。重复等待直接返回相同结果。ClosedUnconfirmed 只证明本地线程已结束，系统工作或资源未证实排空。同步调用仍未返回时不能谎报任一关闭终态。所有权转移至清理线程，析构兜底走相同流程。不得在 GUI、角色调度、输入回调或工作线程析构可能等待的对象。

Worker 首次需要时启动，空闲在条件变量上等待，最多一项工作，不排队，不分离、不强制终止。消费者按不超过 50 ms 的计划间隔 poll，系统调用前后、逐行和发布前检查期限和撤销。10 秒限制接纳结果，不保证 Windows 同步调用已返回。角色级故障判定留 T10。

## 4. B · Windows 配对表

`src/platform/windows/device/paired/` 中的 `makeWindowsPairedSource` 只创建 B 的生产适配。内部 `BleApi` 隔开 SDK 调用与检查逻辑。替身能观察请求的选择器参数、属性、异步状态、取消次数和对象释放，能返回类型化属性、HRESULT 及带长度的合成文本。真实工厂不从配置、环境变量或输入参数加载替身。不开窗口、设备、无线电 watcher 或 GATT。

1. 仅于工作线程用 [C++/WinRT](https://learn.microsoft.com/en-us/windows/apps/develop/cpp-winrt/get-started) 建立 MTA。成功初始化后用作用域对象配对反初始化，准备失败不调用反初始化。按调用逆序在同一线程释放端点及属性、集合、操作对象，最后退出 MTA。用具名函数处理错误与清理。无静态 WinRT 对象或跨线程裸接口。
2. 调用 [BluetoothLEDevice.GetDeviceSelectorFromPairingState(true)](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.bluetoothledevice.getdeviceselectorfrompairingstate)，原样交给 [DeviceInformation.FindAllAsync](https://learn.microsoft.com/en-us/uwp/api/windows.devices.enumeration.deviceinformation.findallasync) 的选择器和附加属性双参数重载，对齐旧查询。请求 [System.Devices.Aep.ContainerId](https://learn.microsoft.com/en-us/windows/win32/properties/props-system-devices-aep-containerid) 和 [System.Devices.Aep.IsConnected](https://learn.microsoft.com/en-us/windows/win32/properties/props-system-devices-aep-isconnected)。限定已配对快照。Windows 的[异步枚举](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/enumerate-devices)可能超过本轮期限，超时拒绝半表。不主动发现未配对设备。
3. 工作线程在创建操作后查询 `Status`。Started 时在可唤醒条件变量上等 25 ms 或剩余时间中的较小值，到期或取消立即转清理。仅 Completed 且仍有效时调用一次 `GetResults`，Error 只取一次 ErrorCode，自行 Canceled 为 Interrupted。调用异常按第 6 节记录。结果过期或撤销后只等终态，不再调用 GetResults 或读取错误正文。没有完成委托或跨线程等待对象。
4. [IAsyncInfo::Cancel](https://learn.microsoft.com/en-us/windows/win32/api/asyncinfo/nf-asyncinfo-iasyncinfo-cancel) 只发请求。操作存在且尚未确认终态时一旦需要撤销，在调用前置已尝试标志，最多调用一次。取消后每轮等满 25 ms 再查状态，使用与已过期期限及撤销标志无关的独立等待，避免空转。即使 Cancel 抛错，也记录首次清理错误，继续等真实终态，实例最终封锁。若持续 Started，保持清理 Pending 和槽不可复用，不能完成 waitClosed。若任一次 Status 本身抛错或给出未知枚举，无法证明终态，记录主错（先前已结算则不覆盖）及清理未确认，若尚未尝试则尽力取消一次。此时不再取结果、不调用 Close，释放本地投影引用并退出 MTA，按 ClosedUnconfirmed 处理，不能复用或假定系统工作已停止。
5. 已知终态时，无论成功、错误、取消或取结果抛错，依次释放属性、端点与集合，再调用一次 [IAsyncInfo::Close](https://learn.microsoft.com/en-us/windows/win32/api/asyncinfo/nf-asyncinfo-iasyncinfo-close)，释放操作投影，最后退出 MTA。Close 失败不重试，记录清理错误并封锁。未取得操作对象不得 Cancel 或 Close，Started 时绝不 Close。ErrorCode 或 GetResults 失败但终态已知且上述清理成功，实例可复用。所有权由具名作用域对象兜底，未初始化成功不反初始化。
6. 逐项核查 [Pairing.IsPaired](https://learn.microsoft.com/en-us/uwp/api/windows.devices.enumeration.deviceinformationpairing.ispaired)，明确为假跳过。容器要求可拆箱 GUID，或旧层兼容的严格 UUID 字符串。GUID 的 Data1、Data2、Data3 按字段数值转 8、4、4 位十六进制，Data4 原顺序分 2 和 6 字节，不做指针重解释。字符串形态先在 SDK 返回的带长度视图上检查码元数。只允许 32、34、36、38，再用至多 38 字节的固定缓冲核对 ASCII、成对花括号及 007 的 UUID 语法。超长、嵌零、非 ASCII 或不合语法就跳过该行，不按返回长度复制，不构造无界字符串。A 私有层将两类有效值还原为规范 UUID 作同轮一致性检查，最终键只取自 007。连接属性仅布尔可用，缺项、空或错型为 Unknown。属性缺失用存在性检查区分，访问失败、配对取值异常或对象失效均为整轮错误。
7. 名称按显式长度调用 A，保留 candidate 和 selected 两项分类。端点 ID 作为不透明值，只在工作线程内按旧规则检查不区分 ASCII 大小写的 `BluetoothLE#` 前缀并按原码元精确判重。不同 ID 分配从 1 开始的本批编号，空 ID 或内有零字符视为缺 ID。B 不把 ID 或原名传给 A，不拼接设备地址。完成批次即释放临时索引。
8. 合成源与真实源遵守同一内存上限。配对原始行最多 4096，单个 ID 或名称最多 32768 个 UTF-16 码元，索引内持有的不同 ID 合计至多 4 Mi 个码元。分配前检查数量、累加与字节乘法。超限或分配失败为 Capacity。此为新增异常输入保护，正常候选容量仍按去重后 128 个容器判断，不按原始行截断。

B 加入 `SelectedQuery` 复用第 3 节请求槽和第 2 节已选规则。C 复用同一工作线程内的 `read` 与 `matchSelected`，无需在已有槽内再启动槽。匹配成功的内部值额外持有规范容器供同一工作内比较，B 对外结果仅含第 2 节的观察值。任何外部输入不得直接构造“已匹配”的容器证据交给 C。

## 5. C · 已选容器和 HID 节点

`src/platform/windows/device/hid/` 的 `SelectedInterfaces` 复用请求槽，每轮只接收明确档案和完整目标键。内部 `inspectSelected` 先调用 B 取得新批次，使用 A 在工作线程生成本轮容器证据。失败立即停止，HID 枚举次数为零。成功才通过可注入的 `HidInventoryApi` 枚举当前本机接口。由 `associateInterfaces` 执行下面的去重、比对和拒绝逻辑，输入为归一化记录，不依赖系统窗口、按键报告或配置文件。

### 只查元数据

1. 依照 [Windows 查找 HID 集合](https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/finding-and-opening-a-hid-collection)，用 `HidD_GetHidGuid` 获得 HID 类标识，`SetupDiGetClassDevsW` 指定 `DIGCF_PRESENT | DIGCF_DEVICEINTERFACE`。本轮独占设备信息集，退出所有路径以 RAII 执行一次 [SetupDiDestroyDeviceInfoList](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdidestroydeviceinfolist)。创建失败不销毁无效句柄。成功结果交付前显式核对销毁结果，失败按 Cleanup 报错。
2. 逐项 [SetupDiEnumDeviceInterfaces](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdienumdeviceinterfaces)，只有 `ERROR_NO_MORE_ITEMS` 为正常结束。仅考虑置 `SPINT_ACTIVE` 且无 `SPINT_REMOVED` 的项。用 [SetupDiGetDeviceInterfaceDetailW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceinterfacedetailw) 在同一次成功调用取接口路径和 `SP_DEVINFO_DATA`。各结构按 SDK 的 `sizeof` 设置 cbSize，缓冲对齐。只把路径当不透明定位符，不从符号链接截取 VID、PID、修订或地址。
3. 通过同一信息集、同一个节点及 [SetupDiGetDevicePropertyW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdevicepropertyw) 查 [DEVPKEY_Device_ContainerId](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-device-containerid)，仅接受 `DEVPROP_TYPE_GUID` 和 16 字节。与 BLE 使用同一转换及 007 算法。独立有效的其他容器排除，不读取它的硬件 ID 或状态。UUID 整数 0（NULL）等同归属未知，按 Container/Unconfirmed 拒绝整轮。整数 1 为已辨认的系统根，保留为独立的 Root 归属，只参与一致性检查，不进入候选。两个保留值均不可产生实体键。
4. 对同容器节点查 [DEVPKEY_Device_HardwareIds](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-device-hardwareids)，只接受 `DEVPROP_TYPE_STRING_LIST`。对属于目标系列的节点调用 [CM_Get_DevNode_Status](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_devnode_status)。返回 `CR_SUCCESS`、有 `DN_STARTED`、无 `DN_HAS_PROBLEM` 才记录正常，不以没有错误提示推断设备正常。配置管理器失败保留 CONFIGRET，其他系统调用失败立即保存 Win32 错误，分域报告。
5. 变长属性和路径先探长度。仅 `ERROR_INSUFFICIENT_BUFFER` 且需要正长度时分配。长度变化最多再完整探取一次，仍不稳定拒绝。按**字节**检查固定头偏移、返回长度、分配长度、UTF-16 对齐及边界内终止，路径须非空且无内嵌零，字符串列表必须完整双零结尾且中间无空项。允许的尾部仅为零填充。不得先调用无界字符串函数。枚举计数包括非活动项，最多成功枚举 4096 项。索引 4096 仍需再查一次，正常结束才符合上限，成功读出第 4097 项立即 Capacity，其他错误仍按系统失败处理。每次探取或实取需要的缓冲最多 1,048,576 字节，含固定头和终止符。对每次活动项的完整路径长度（不含终止符）累加，含重复项与其他容器，最多 4,194,304 个 UTF-16 码元。长度比较先于复制和累加，字节上限加一即使同时对齐错误也优先 Capacity。

### 型号、重复和不确定性

**路径与节点先核对。** 在同一设备信息集内以 `SP_DEVINFO_DATA.DevInst` 为节点键。先登记每个有效活动项的路径、节点键及规范容器（含 Root 和全部非目标容器）。只有归属核对全部通过，再处理目标节点的型号和状态。枚举过程的 NULL 或读取失败立即终止。任何路径只能指向一个节点，同一节点只能对应一个容器。逐项先比较路径，再检查节点，路径复用而节点变化为 Interface/IdentityConflict，同一节点在同路径或不同路径上指向不同容器为 Container/IdentityConflict。即使两条都不属于目标也检查。Root 以外各独立容器须核对 007 键，若同键不同 UUID 也按 Container/IdentityConflict 处理。

路径用带显式码元数的 [CompareStringOrdinal](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringordinal) 忽略大小写。仅 CSTR_EQUAL 合并，CSTR_LESS_THAN 或 CSTR_GREATER_THAN 才代表不同。返回 0 立即保存 GetLastError，按 Interface/System 报 Win32 原码并拒绝整轮，不继续排序或查节点。不得把可能失败的比较直接用作只能返回布尔的有序容器比较器。对已登记项做有界逐项比较即可。每个目标节点只查一次型号和状态，避免不同路径得到不同元数据。同路径同节点同容器合为一条。不同路径即使同节点也保留，计入去重后的接口数。

**硬件 ID 整串规则。** 对照 [HID 硬件 ID 形式](https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/hidclass-hardware-ids-for-top-level-collections)及[旧版 BLE 系列测试](../../apps/windows/motedeck/tests/test_chromecast_recovery.py)。下列语法只用于硬件属性的单条 ID，不用于路径。ASCII 大小写不敏感，必须从头到尾匹配，不去空白。H2、H4、H8 分别表示恰好 2、4、8 个十六进制位。方括号表示可选，出现次序及次数固定。

| 类别 | 整串语法及处理 |
| --- | --- |
| HID 型号 | `HID\VID_H4&PID_H4[&REV_H4][&MI_H2][&ColH2]`。 |
| BLE 型号 | 前缀仅 `BTHLEDEVICE\{00001812-0000-1000-8000-00805f9b34fb}_` 或 `HID\{00001812-0000-1000-8000-00805f9b34fb}_`，紧跟 `DEV_VID&H2H4_PID&H4[_REV&H4][_CH8][&ColH2]`。来源 H2 不属于 VID。 |
| 纯类别 | 仅 `HID_DEVICE`、`HID_DEVICE_UP:H4_U:H4`、`HID_DEVICE_SYSTEM_` 加 MOUSE、GAME、KEYBOARD、CONTROL、CONSUMER 之一。无型号证据，单独忽略。 |
| 其余 | 不接受无前缀的片段、任意前后缀、尾部字段重复、混搭分隔符或跨行拼接。错构和未知整串均按下列第 1 条处理。 |

1. 目标容器中任一节点有未通过整串语法的条目，即使同时有合法三元组仍为 Hardware/Unconfirmed。只有纯类别或空列表也为 Hardware/Unconfirmed，列表本身编码损坏则按第 6 节 Malformed。不可从简写和另一条目的修订拼出完整型号。
2. 合法型号无 REV 时记为简写。节点内先比较全部型号的 VID/PID 和所有完整 REV，不同则 Hardware/IdentityConflict。重复三元组及同型号简写合并。只有确定为其他 VID 或其他 PID 的一致节点可排除，只有目标简写为 Hardware/Unconfirmed。仅 `18D1:9450` 和 `18D1:9451` 有完整修订时可入选，不限定 REV 取值。
3. 按首次枚举到节点的顺序逐个处理。各入选节点的三元组必须一致，否则 Hardware/IdentityConflict。查状态未启动或有问题则 Node/Unconfirmed。全部接口被排除为 EnumerateHid/NoInterface。任何不可恢复错误丢弃整组，下一次显式请求从配对重新开始。不得依据多个接口的先后次序选取消费控制集合。

### 结果的寿命

成功返回仅限 Receiver 工作侧的可移动、不可复制 `LocalInterfaces`，包含所选观察值、各节点的 `vid/pid/revision`、状态及本轮可用的私有路径列表。只有本地适配层可在同一处理步骤中通过受限访问器逐个取得路径视图，禁止交给业务结果、日志、测试宿主输出或 IPC。公开汇总仅含名称分类、连接三态、型号、修订、节点正常标志和数量。没有打开句柄、预解析数据或原始输入。C 的 poll 只交给接收工作侧，不向 GUI 投递此类型。

一组结果只供当前请求使用，结束、取消、绑定变化即销毁。新请求永不使用旧路径。系统枚举无法保证随后的打开仍是同一节点。T05b 对实际共享读句柄或 Raw Input 来源重新核对归属及唯一消费集合，旧结果无法授权继续接收。这里无需模拟打开成功。

## 6. 失败、诊断与隐私

主错 `Failure{step, reason, optional<SystemError>}` 和清理快照独立。系统错误只含 `domain, uint32Code`，按实际 HRESULT、Win32、CONFIGRET 的原码位模式保留，不取异常文本。成功码、无原码及本地校验错误不带系统码。捕获分配异常优先 Capacity，未识别异常为当前步骤 Unexpected。下表无特别说明的 API 失败中，E_ACCESSDENIED、ERROR_ACCESS_DENIED、CR_ACCESS_DENIED 为 Access，其余为 System。Windows 返回值和错误域不得错配。

| 操作或证据 | 固定 step / reason 与系统码 |
| --- | --- |
| start、checkChoice | Closed、Busy、InvalidProfile、InvalidKey、Stale、Timeout、Cancelled、StartFailed、期限溢出、准备分配和目标 `parseEntityKey` 的 Capacity 均为 Request，均不带码。封锁后尚未关闭的 start 直接给 Cleanup/CleanupFailed 及首个清理码。 |
| MTA、选择器、FindAllAsync | 初始化失败用 Apartment，其余用 EnumeratePaired，按 HRESULT 域。未启动线程用 Request/StartFailed。 |
| Status、ErrorCode、GetResults | EnumeratePaired，保留调用失败或 Error 状态返回的 HRESULT。Error 状态却没有失败码、未知 Status 为 Malformed。自行 Canceled 为 Interrupted。Status 无法确认同时记清理未确认。 |
| BLE 集合、条目、属性 | ReadPaired。访问抛错按 HRESULT，缺配对对象或无法确定配对类型为 Malformed。未配对、缺失或错型容器按第 4 节跳过，错型或缺失连接仍为 Unknown。行、名称或端点索引越限为 Capacity。 |
| 工作线程外部源 | A 的 PairedSource::read 未转换的普通异常为 ReadPaired/Unexpected，分配失败为 ReadPaired/Capacity。已明确返回的 Failure 原样传递。 |
| 完整批次归类与成员核对 | Match。配对容器转换的 007 Capacity、构造表及发布前分配失败、超过 128 个容器均为 Capacity。其余为 ProfileConflict、IdentityConflict、NotFound、Unconfirmed，无系统码。 |
| 信息集创建、枚举、节点详情 | 创建、枚举错误和原始行超限为 EnumerateHid。详情、路径、路径累计量及路径比较为 Interface。长度与数量超限为 Capacity，探长不合理或返回畸形为 Malformed。比较返回 0 固定为 System。API 失败用 Win32 域。 |
| 容器和硬件 ID 属性 | Container 或 Hardware。缺属性（ERROR_NOT_FOUND）为 Unconfirmed 并保留 Win32 码。错型、非法长度、无界终止为 Malformed。007 容器转换分配失败为 Container/Capacity。归属、型号的冲突或不足按第 5 节。 |
| 变长缓冲及节点 | 第二次实取仍要扩容则按原步骤 System 加 Win32 ERROR_INSUFFICIENT_BUFFER，超过上限优先 Capacity。节点状态查询失败为 Node 加 CONFIGRET，调用成功而状态不正常为 Node/Unconfirmed，不把问题号当作 CONFIGRET。 |
| 清理 | 固定 Cleanup/CleanupFailed。Status 无法确认、Cancel 或 Close 抛错保留首个清理 HRESULT，信息集销毁失败取 Win32 原码。其他清理不明无系统码。 |

读取中最先发生的不可恢复错误优先，保留至结算。已到期或主动撤回的主错优先级及清理可见性按第 3 节。未结算且只有清理失败，主错取清理错。主错在前、清理失败在后则两者独立保存。清理失败锁存至关闭，禁止通过另建实例宣称旧实例已清理。错误不能逃出线程或析构。

映射到 [005](../005-process-logging/plan.md) 的 reason 时，InvalidProfile → unsupported，InvalidKey、ProfileConflict、IdentityConflict → identity，Closed、Stale → stale，Busy → busy，StartFailed、NotFound、NoInterface → unavailable，Capacity → capacity，Unconfirmed → unconfirmed，Access → access，System、CleanupFailed → io，Malformed → format，Timeout → timeout，Interrupted → interrupted，Unexpected → unknown。主动 Cancelled 无原因。

本库无日志文件和直接写日志依赖。调用方在 [005](../005-process-logging/plan.md) 可用的操作边界上接入。Service 的选择操作用 `DeviceSelect`，Receiver 的连接操作用 `DeviceConnect`。操作开始、正常取消、拒绝继续、实际失败分别用 Begin、Cancelled、Skipped、Failed，后两者附上表原因及适用系统码。只有完整操作成功才用 Ok，不把一次枚举当成选定或连接成功。不传 stage、count、请求或其他可选字段。保留固定状态供调用者和验证替身观察，记录失败不得改写业务结果。T05b、T05c 和 002 T11 单独验证角色日志、轮转及导出。

源、结果及异常对象不能提供通用字符串化或调试输出。除专用本地数据结构外，不保存端点 ID、设备实例、UUID、实体键及片段、蓝牙地址、HID 路径、名称原文或任何可逆形式。不输出报告、账号、令牌、用户数据或声音。合成输入只在隔离进程中构造，失败断言仅输出场景编号、布尔、枚举和差异计数。真实检查入口只输出第 7 节允许的固定字段。

## 7. 目标、交付增量和验证

按 [004](../004-build-skeleton/plan.md) 复用根工程、x64、VS 2022 v143、CMake 3.24.2、C++17、动态运行库、Qt 5.13.2 MSVC x64 及测试专用 GoogleTest v1.14.0。在 `src/CMakeLists.txt`、`tests/CMakeLists.txt` 按顺序局部追加，每次先复核当前清单。每项独立生成一个静态库、一个离线测试目标，不更改四程序或已有 `motedeck_windows` 的传递依赖。

| 范围 | 生产目标和依赖 | 测试增量 |
| --- | --- | --- |
| A | `motedeck_device_discovery` 在 `src/device/discovery/`。公开链接 `motedeck_config` 的实体类型，私有 `motedeck_core` 取目标档案。只用 007 实体 API，不引入配置读写、私有头或第二份摘要实现。 | `motedeck_device_discovery_tests`，`tests/device/discovery/`，前缀 `discovery.`。可用合成快照核对 007 的冲突保护。 |
| B | `motedeck_windows_paired` 在 `src/platform/windows/device/paired/`。公开链接 A，私有 `windowsapp` 用于 C++/WinRT。Windows SDK 提供头和导入库，不引入 NuGet 或 Python WinRT。 | `motedeck_windows_paired_tests`，`tests/device/paired/`，前缀 `paired.`。增加只查配对的手工宿主。 |
| C | `motedeck_windows_hid_inventory` 在 `src/platform/windows/device/hid/`。公开链接 A，私有链接 B、`setupapi`、`cfgmgr32`、`hid`。 | `motedeck_windows_hid_inventory_tests`，`tests/device/hid/`，前缀 `inventory.`。只给同一手工宿主补充 HID 复核模式。 |

所有静态库使用 `motedeck_configure_library`，新增自动测试在现有测试分支用 `motedeck_add_test`、私有链接对应库和 `GTest::gtest_main`。需跨进程断言输出时测试夹具由本组负责，不能在产品入口增加探针。沿用 PRE_TEST、发现和用例各 30 秒，GoogleTest 关闭时所有测试及实机宿主均不存在。原 core、buttons 独立测试无 Qt 依赖。007 已有 Qt Core 供实体键使用。Windows SDK 的导入库只在对应平台静态库声明，首次链接后核对实际导入。SetupAPI 使接口和节点来自同一查询，避免解析路径。仅按设备名称、硬件 ID 或使用快照外部工具不能确定容器归属。无需额外蓝牙服务、HID 读权限、驱动、第三方包或许可。若现有 SDK 无法提供所需头库，记录编译阻塞，另审构建变更。

### 独立实机宿主与离线控制测试

`tests/device/manual/` 仅在 BUILD_TESTING 下以 `add_executable(motedeck_device_probe EXCLUDE_FROM_ALL ...)` 和 `motedeck_configure_target` 生成控制台程序，输出到 `tests/$<CONFIG>/`，不登记 CTest，不自动执行。宿主内的具名 `runProbe` 由手工目标和 B、C 各自的测试目标以相同实现文件构建。注入权限及交互环境、输入、输出、源工厂和复核器。仅手工目标包含实际控制台与设备工厂的入口组装。B 的隔离子进程复用同一控制台输入适配，权限和配对源用合成替身，其余离线检查继续使用替身和调用计数。权限核查使用进程令牌 TokenElevation（宿主私有链接 advapi32），核对本进程未提升、TokenSessionId 非零、TokenUser 非 LocalSystem、LocalService、NetworkService，查询返回的身份值用完立即释放，不输出。对无法判断、提升令牌、系统服务身份或非交互会话拒绝。用 GetConsoleMode 核对标准输入、输出和错误均为控制台，不回显用户输入。生产程序无任何测试参数。

1. B 只接受一个 `--paired`，C 另允许一个 `--interfaces`。参数、权限或控制台不合格退出 2。用户选定一种固定名称分类并明确首次同意只读检查后才创建源和刷新。取消、EOF 或无效选择退出 3，零次设备查询。
2. 首轮只查配对。按候选名称位过滤，目标数量非一、第二次确认拒绝或丢失交互条件立即停止。前两者退出 3，交互环境失效退出 2。均无第二轮及 HID 调用。不得用其他设备信息或短键帮助猜测。
3. 确认后用同一 Catalog、Round、固定档案及完整键检查资格，失效退出 4。通过才调用一次 B 或 C 的已选查询，新读配对表一次。手工模式由同一查询的工作线程在匹配完成与查 HID 之间执行额外的只读条件检查。用本次新批次的 candidate 规则重新确认该分类仍只有一个且是原键，selected 结果也含该名称位。任一不符为 Match/Unconfirmed，退出 4。此条件仅限测试宿主，不限制普通已选复核。B 的 SelectedQuery 和 C 的 SelectedInterfaces 提供可缺的值参数 `requiredUniqueName`，仅取两种名称分类之一。普通调用不传。由 A 在工作线程用同一批次重建临时表，按名称位统计后销毁，不能把该表写入 Catalog。重建本身失败时保留首错。该参数只能缩小资格，不能替换目标或绕过 A。HID 枚举只在 `--interfaces` 且全部通过后发生一次。
4. 成功取得观察退出 0，任何查询失败或到期退出 4。所有出口均先关闭已建所有者并等待本地工作结束，清理未确认优先退出 5。操作仍未返回的阶段不得提前退出。允许输出操作种类、固定名称分类、目标数量、配对布尔、连接三态、同容器核对布尔、节点正常布尔、去重前后接口数、VID/PID/REV、阶段、原因、系统错误域与码、清理结果。不能输出其他设备详情、输入原文、地址、键或路径。实际命令和逐项判据见[任务清单](tasks.md)。

**体积。** 不向发行目录添加静态库、测试或宿主。各项在相同工具链、相同其他提交的 Release 目录前后列出四个入口、符号、依赖、静态库和测试文件大小。预期新增分发文件及四个入口的链接增量为零，异常差异逐一归因。T05b、T05c 链接后重新实测 Receiver 与 Service 的代码及导入增量。安装包、许可与干净机交 [001 T08](../001-client-conventions/tasks.md)。本项无翻译或 QSS 变化。英文标识、注释、具名线程函数及 RAII 遵守 001。

## 8. B-R2 · 临时输入模式与在途取消（第 3 版）

本节仅细化第 7 节手工宿主及 B 的隔离测试，覆盖 AC-06、AC-09 至 AC-12。保留 A 的请求槽、B 的 WinRT 操作、两次同意、退出码、普通权限门槛及 C 的接口。后续 C 宿主复用相同的控制台入口。没有新增设备能力、配置项、启动参数或线上协议。

### 为什么需要临时模式

Windows 的 [Ctrl+C 和 Ctrl+Break](https://learn.microsoft.com/en-us/windows/console/ctrl-c-and-ctrl-break-signals) 在常规模式下由进程处理器接收。关闭 `ENABLE_PROCESSED_INPUT` 时，Ctrl+C 改为进入[输入缓冲区](https://learn.microsoft.com/en-us/windows/console/console-input-buffer)的按键记录。首轮和复核等待期间没有提示读入，只有标志轮询。额外读取按键可能消耗用户留给后续提示或命令行的内容。拒绝全部原关控制台又会缩小可用范围。选择在手工宿主生命周期内按需启用处理位，保持原有处理器和控制者撤销路径。

### 进入、执行、退出

1. **处理器。** 沿用 [SetConsoleCtrlHandler](https://learn.microsoft.com/en-us/windows/console/setconsolectrlhandler) 装上本进程具名处理器并解除继承的忽略 Ctrl+C 状态。仅对 CTRL_C_EVENT、CTRL_BREAK_EVENT 原子锁存取消并返回已处理。只访问具有进程寿命的标志，不触碰请求、控制台、日志或栈对象，不在回调中等待。不得清除已到达的中断或在复核时重置。注册或启用失败不查询。控制者在全部查询及模式收尾后才移除已安装的处理器。进程退出不产生依赖此属性的后续子进程。
2. **先核对环境。** 参数、普通权限、交互会话及三个标准流按第 7 节核实。未通过不改模式。首次提示前在同一进程用 [DuplicateHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-duplicatehandle) 创建不可继承、同访问权的 stdin 副本，原句柄由宿主环境保留。复制失败、读不到原始模式或实际非控制台输入均停止。不得用 `CONIN$` 重新打开、重定向标准流或绕过权限。副本只解决收尾时原句柄失效的问题，[模式仍属于同一输入缓冲区](https://learn.microsoft.com/en-us/windows/console/console-modes)。
3. **临时启用。** 输入适配在控制者线程独占本次副本与清理责任。通过 [GetConsoleMode](https://learn.microsoft.com/en-us/windows/console/getconsolemode) 读取 `initial`。若处理位原开，不调用 SetConsoleMode，也不在退出时重写。原关则先记录“已尝试修改”，用 [SetConsoleMode](https://learn.microsoft.com/en-us/windows/console/setconsolemode) 写入 `initial | ENABLE_PROCESSED_INPUT`。成功后复读，确认该位已开。设置失败、复读失败或位未开启都不发起查询，仍走第 5 步。此时已经明确读到的中断按原取消路径处理。准备输入模式不代表用户同意查询。
4. **沿用一次结算。** 提示期间以有界等待配合中断标志，保留提示读入时对已有 `0x03` 记录的处理。每次提示读入后先核对当前三个标准流，再判断中断、EOF 或同意。进入首轮、进入复核、轮询等待及使用成功观察前检查标志。等待期间只检查标志和查询结果，不读取、扫描、清空或重放输入队列。控制者观察到中断时按第 3 节撤回在途工作，不再启动下一步。已结算的首错或到期保持原判，迟到成功不再交付。先收尾复核所有者，再收尾 Catalog，均经 close、waitClosed。重复中断不缩短等待，也不触发第二次清理。
5. **显式还原。** 所有正常及异常出口都经过同一具名收尾函数，返回清理结果再决定退出码。若尝试开启过，使用原副本重读 `current`。处理位已关可直接确认。若仍开，只写 `current & ~ENABLE_PROCESSED_INPUT` 并复读确认目标位已关。禁止整字回写启动快照。还原前读取失败不得盲写。原来已开的情形无还原责任，外部关闭它也不主动重新开启。所有路径都继续关闭自有副本并注销处理器，原 stdin、stdout、stderr 不关闭。RAII 在未显式收尾时兜底，已完成的操作不重复。保留最早的清理失败，其他清理仍尽力完成。
6. **错误优先级。** 适配准备失败或交互条件失效为 2，交互仍有效的拒绝、EOF 或用户主动中断为 3。查询已经结算失败或到期保留 4。成功观察且清理确认才为 0。任何查询清理未确认，或还原读写、核验、自有副本释放、已装处理器注销失败，优先为 5。启动设置失败但清理已确认仍为 2。不得提前报告整体清理成功。单次查询与最终清理应能区分。受控输出只使用固定状态和适用错误码，无模式值、句柄或输入记录。输出通道不可用时仍以退出码判定。

该保护限于常规前台使用期间的受控退出。设置和复读是分开的系统调用，没有原子跨进程位更新。尽力保留恢复前读取到的其他位，无法辨认外部程序对同一处理位的竞争写入，也不能保证宿主被强制结束时执行收尾。不得用全局钩子、写注册表、读取无关输入或常驻监视绕开此限制。

### 离线测试和目标边界

- 将具名处理器、临时模式管理和 Win32 提示读入放在 `tests/device/manual/` 中可复用的测试专用实现，由手工宿主和 `motedeck_windows_paired_tests` 私有编译相同源。提供窄的模式读写、复制及清理替身，验证不了解真实控制台也可断言的失败顺序。实际设备工厂的入口组装和 `wmain` 只在 `motedeck_device_probe`，无自动测试参数。私有控制台驱动仅放在 `tests/device/paired/`，仅在 `tests/CMakeLists.txt` 登记这些测试源及必要的目标私有设置。不改变生产目标或 004 的测试发现方式。
- 使用 Windows SDK 的 Win32 控制台 API 和 Kernel32。Windows 自带的 [ConPTY](https://learn.microsoft.com/en-us/windows/console/createpseudoconsole) 只供本轮 GoogleTest 验证真实输入事件。桌面系统需 Windows 10 1809 或更新版本及具备对应声明的 SDK。测试环境缺少所需能力时该项记录阻塞，不能跳过或转用用户控制台。仅用替身修改标志不能证实系统在输入模式原关时会送达信号。在同一测试程序的独立子进程内组合真实控制台输入、共用控制器与合成源，避免访问设备和更改父进程的输入模式。无需新测试框架、第三方运行库或驱动。手工宿主无需 ConPTY，四个发布入口的系统要求不改变。依第 7 节与 M2 核对导入和实际字节增量。
- 父测试按 [Windows 伪控制台创建流程](https://learn.microsoft.com/en-us/windows/console/creating-a-pseudoconsole-session) 建立两对私有同步管道和独立无窗口伪控制台，不继承光标。使用扩展启动属性 `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE` 只启动自身的单个隔离用例，防止递归。父进程不附着子控制台，不转发用户输入。子进程只用合成工作、固定测试标记和受控输出，不能走设备工厂。真实输入验证只从本次私有管道送入 `0x03`，禁止向共享控制台广播或用直接置标志代替。Ctrl+Break 已有独立处理器分支，保留合成控制回归，不将 `0x03` 结果冒认为真实 Ctrl+Break 实测。
- 分开处理输入、持续排空输出和进程等待，启动后及时释放父侧多余端点。按[关闭语义](https://learn.microsoft.com/en-us/windows/console/closepseudoconsole)，不得在唯一的排空线程上阻塞关闭。正常路径先核对目标查询已撤销、宿主返回、模式恢复和子进程退出，再关闭伪控制台并等输出结束。禁止把关闭伪控制台引发的退出当作取消成功。失败路径只回收本例创建的进程及资源，有界等待、继续排空，不能遗留后台任务或影响其他会话。详细反例及时间预算见[任务清单](tasks.md)。

## 9. B-D1 · 零候选的受限对照

### 9.1 现有证据能定位到哪一步

[旧版配对选择](../../apps/windows/motedeck/src/motedeck/remote_selection.py) 的 `candidate_key`、候选循环及[旧版已选查询](../../apps/windows/motedeck/src/motedeck/chromecast_device_windows.py) 都从配对状态为真的 BLE 选择器开始，使用有筛选器和附加属性的重载，请求 AEP 容器。候选先读容器，再按名称判断。旧版候选循环没有先用 `Pairing.IsPaired` 丢弃行。按第 2 节保留名称筛选与 007 容器规则。

已审 B 的 `windows_paired.cpp` 同样使用双参数重载，额外请求 AEP 连接位。`paired_source.cpp` 的 `appendRow` 先排除配对位为假的行，再跳过不可用容器，之后才投影名称、端点及连接。缺配对对象、读取抛错或归属冲突应是失败，不能正常输出候选数。连接为假、未知或缺端点 ID 本身都不会把合法候选变成零。`probe_control.cpp` 只在 Catalog 成功后按所选名称位计数。两次首读只把范围缩小到本次集合、行筛选、名称归类及计数，无法从零反推是哪一项。

微软的[设备选择器说明](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/build-a-device-selector)列出未指定种类时的一般默认值 DeviceInterface。[属性表](https://learn.microsoft.com/en-us/windows/apps/develop/devices-sensors/device-information-properties)将 `System.Devices.Aep.ContainerId`、`IsConnected`、`IsPaired` 列在 AssociationEndpoint 下，其中配对状态供 `DeviceInformationPairing.IsPaired` 使用。[配对状态选择器](https://learn.microsoft.com/en-us/uwp/api/windows.devices.bluetooth.bluetoothledevice.getdeviceselectorfrompairingstate)传 true 只要求配对对象，[FindAllAsync](https://learn.microsoft.com/en-us/uwp/api/windows.devices.enumeration.deviceinformation.findallasync)可显式指定种类。优先核对返回对象的实际 Kind 和配对门槛。静态接口说明不能证明这台机器的双参数重载实际返回了哪种对象，也不能证明旧版在同一时刻成功。不得据此直接删去配对检查、增加猜测性回退或改用另一种容器属性。

### 9.2 一次对照与目标约束

单独的 `motedeck_paired_contrast --chromecast` 仅作测试，不给封存的 `motedeck_device_probe` 增加模式。拒绝额外参数、自由名称和外来键。沿用第 7、8 节普通权限、交互条件、三个控制台句柄、控制事件和输入模式清理。现场验证者先确认可见前台会话、唯一获准的 Chromecast Remote 及当前允许只读检查。无可信现场确认不启动。程序用英文固定提示明确指定目标、每步只读范围和取消方式，不回显输入。

1. 第一次单独输入 `YES` 才创建源并发起 `ExplicitAep`。调用 `BluetoothLEDevice::GetDeviceSelectorFromPairingState(true)`，非空原样传给 `FindAllAsync(selector, names, DeviceInformationKind::AssociationEndpoint)`。只请求 B 原有两项属性，沿用其顺序和 `makePropertyNames`。本轮只认第 2 节的 Chromecast 候选分类，不能改选另一别名。显式查询失败、返回的目标 Kind 不符、同名原始行多于一条或无法确认唯一有效候选时就此停止，记录具体阶段。重复行即使可归并也不用于本次逐行对照，不改变正式候选规则。
2. 只有上述目标唯一、配对位为真、容器和完整键一致、查询完成且已确认清理时，才显示第二个独立提示。操作者核对仍是同一台、状态稳定后再次输入 `YES`。同一会话发起 `Original`，重取配对选择器，用 B 的 `FindAllAsync(selector, names)`。不手写 AQS，不改变附加属性、名称规则或行顺序。两次均只准一次 FindAllAsync，不根据结果重试、切换分类或扩大到未配对设备。不调用已选复核、HID、连接、配对、监听器、GATT、设置或用户配置。没有第三次枚举。
3. 原始配对集合与 B 一样可能包含其他设备。只在各条目本次返回的数据内判别固定名称和校验归属，不向系统索取清单以外的信息。只有指定分类的阶段可出工作侧，禁止输出其他设备、名称类别分布、枚举总数及任何可对应到别的实体的字段。对非目标不做额外属性查找、身份定位或持久化。消息、输入及最终输出不作日志。

### 9.3 复用边界与数据流

**工程。** 在独立的 B-D1 开发副本从 T07-R3 的 23 项源和受审基准开始。封存 B、C 的副本不动。改动限 `tests/device/paired_contrast/`、两处 CMake 清单、B 的 `windows_paired.cpp` 及同目录新增私有 `windows_item_p.h`。将原 `WindowsResults::item` 的空值检查和 `WindowsItem` 包装提为共用的 `paired_detail::makeWindowsItem(DeviceInformation)`，保留原有投影、HRESULT、文本和寿命。此私有头仅在 B 平台实现及对照适配内包含，不添加生产入口、模式或运行时选择。原查询的重载、源接口、B 其他实现和 A、007 均不改。若无法满足此边界先回到方案审查。

**真实适配。** 在测试专用源中实现 `ContrastApi`，满足 B 私有 `BleApi` 接口。把两个调用形态封在单一具名函数中，除是否传第三参外共用 MTA、选择器、两项属性、SDK 操作及结果访问。用可注入的窄调用接口逐项断言重载、参数和次数。操作逐一转发 Status、Cancel、ErrorCode、GetResults、Close，未知状态保持 Unknown。使用 B 已有 `makePairedSource`、`OperationLifetime`、`appendRow` 执行真实的取消、清理、属性提取和行筛选。不得自建另一套等待、配对资格或候选算法。每个 SDK 行以同一个 DeviceInformation 经上述工厂交还 B。

**工作内观察。** 结果适配在交回行前对已有的 Name 做一次带长度的 `classifyName(...).candidate`，仅作定位。沿用 32768 码元上限、空名及嵌零规则。仅命中 Chromecast 时观察此行 Kind，记为 Aep、Interface 或 Other。用行及属性的转发替身观察 B 实际调用及返回值，不改返回、顺序或跳过条件。记录 `isPaired`、请求容器时无可用属性、属性种类、通过容器后进入 `name()` 的事实。未命中者只做原投影。额外观察抛错按 ReadPaired 映射，不冒充原查询的筛除证据。禁止直接保存 Name、Id、GUID、原始属性、SDK 对象或它们的视图作观察日志。

**同一实体。** `ContrastSession` 使用 A 的一个 `QuerySlot`，每一步在同一工作线程执行一次 `PairedSource::read`，成功后将完整批次交 `buildCandidates`。共用只读的名称位计数函数对照原 `runPaired` 计数条件。对照器只保存一个指定目标的私有引用值，取自唯一通过的显式查询行。以 007 验证过的 UUID 文本去成对括号与分隔符、按文本高低位还原 16 字节，完整键由 `entityKeyFromContainer` 取得并与候选全键核对。仅在本次工作会话内比较，控制者只持有会话及固定摘要值。拒绝跨会话、跨进程或由外部输入构造引用值。首轮结束释放批次和 SDK 对象，第二轮在已通过原来源配对和容器检查的行中按此引用比对。两侧全键和 UUID 均相同才称 Same。任一方向矛盾按 Match/IdentityConflict 拒绝。没有有效容器时不得按名称推定身份。同名新实体不能借用前次证据。工作结束或放弃第二次时先关闭、等待排空，再销毁会话私有值，所有出口不得残留。

**结算。** 每步独立使用第 3 节的 10 秒预算，提示等待不占用查询期。首步完成并获 Confirmed 后才受理第二步。交互失效、拒绝、中断、到期、清理失败后禁止后继查询。按第 3、4、6、8 节执行一次结算，轮询只取一次，异常、未确认清理或撤销不发布该步摘要。分配异常归当前步骤 Capacity，批次与候选判据不一致为 Match/Unconfirmed，不得降为零。控制台条件失效退出 2，拒绝、取消、缺少唯一目标或无法确认同一实体退出 3，调用失败、矛盾或到期退出 4，任一清理不明优先退出 5。两次唯一目标均可确认 Same 且清理完成才退出 0，与 H1 通过无关。

### 9.4 摘要与解释

仅允许输出固定目标标签、ExplicitAep 或 Original、下表状态、目标候选数分档 Zero/One/Many、已确认目标的连接三态、Same/Unknown/Different、步骤、原因、系统错误域与码、两类清理状态及退出码。各轮在完整成功且清理确认后输出。原始同名多行只输出 Ambiguous，不输出各行事实。对照期间操作者报告状态变化时，记录为时序不确定，不能判定根因。

| 阶段 | 确定条件及判读 |
| --- | --- |
| NoNamedRow | 本轮未见匹配固定分类的行。若第二轮在有效行中找到了同一实体但分类不匹配，单列 NameFiltered，不输出原名。否则无法区分未返回与名称不匹配，禁止推断未配对。 |
| PairingFiltered | 唯一同名行的 IsPaired 为假，未取其容器。证明当前实现的行过滤位置，不能证明被排除的就是获准实体，更不能直接绕开检查。 |
| ContainerAbsent / ContainerType / ContainerRejected | 唯一同名行配对为真，分别为 WindowsItem 返回空属性、非 Guid/Text、是 Guid/Text 但未进入 B 的名称投影。空属性含无法投影，不猜测底层实际类型。三者均无已核对身份。 |
| Candidate | 唯一同名行完成投影，候选名称位计数为 One。Original 与 ExplicitAep 都成功且身份相同，说明本次未复现，不能把先前两次归因为连接状态。两值均不同则为 Different，停止并视为实体变化。 |
| Ambiguous / Error | 多行、同批身份不唯一或状态不可核实不得选第一行。真实错误按第 6 节保留，优先于阶段归类。 |

两轮基于不同时间，差异只为后续修复提供线索。明确记录实际 Kind、丢失阶段和能否比对身份。若显式 AEP 成功而原查询出现过滤，可据对应字段为单一缺陷另起修订。若仍无法定位，先列缺少的具体证据，不自动再查。两项属性与旧版单属性的差异此次未单独验证。

**依赖。** 只在 BUILD_TESTING 下增加 `motedeck_paired_contrast_tests` 和显式手工目标 `motedeck_paired_contrast`。前者按 004 注册 `contrast.`，使用合成 SDK 和权限输入，不链接可启动实测的入口。后者沿用现有探针的 EXCLUDE_FROM_ALL、EXCLUDE_FROM_DEFAULT_BUILD、普通权限和测试输出目录。复用 `console_input.cpp`、`motedeck_windows_paired`、已有的 Windows SDK、windowsapp、advapi32 和测试专用 GoogleTest。手工目标不链接 GoogleTest。无新增第三方、驱动、发布文件或四程序依赖。M2 比较 B 库、测试、手工目标和发布字节变化，M3 检查脱敏。现场只用新对照目标，正式 H1 仍使用原封存版。
