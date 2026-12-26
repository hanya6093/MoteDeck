# 001 · 实施方案

对应[需求与验收标准](spec.md)和[任务清单](tasks.md)。以下是新工程的设计，路径相对拟建的 `apps/windows/motedeck-cpp/`。现有 Python 客户端继续作为行为对照。

第一阶段随功能接入翻译、QSS、诊断、异常回退及隐私保护，用正常启动和操作检查效果。第二阶段用独立资源副本和临时日志目录验证异常路径，检查不同 DPI 和干净环境下的发布包。第三阶段复用同一套机制验证语音界面与业务。

## 启动顺序

按 [Spec 002 的进程职责与生命周期](../002-client-architecture/spec.md)分别初始化。每个进程尽早启用本地诊断，清理结果记录后再关闭日志。

- **Service**　初始化 Qt Core 和翻译，检查上次清理与配置状态，再创建原生托盘和菜单。恢复受阻时托盘仍能提供状态与设置入口。进程不链接 Qt Widgets，不依赖 Widget 创建托盘。
- **Widget**　创建 `QApplication`，加载翻译，连接或请求启动后台进程，取得已保存主题后应用公共和主题 QSS，再显示窗口。后台不可用时使用可用的本地资源展示恢复状态。再次打开只查询当前会话，不重跑冷启动自动连接。
- **Receiver 与 Watchdog**　按职责初始化后台组件，向显示端传递稳定的状态码和结构化参数。最终文案由 Widget 或 Service 在各自进程翻译。

## 翻译与英文构建 · AC-01 至 AC-03

1. C++ 使用 `tr("Select device")` 等英文源文案。非 QObject 上下文使用有稳定上下文名的 `QCoreApplication::translate()`。`.ui` 中的界面文本保持可翻译。使用完整句子与 `%1`、`%n` 等占位符，配置键、协议值、日志事件名和设备标识保持稳定。
2. 显式运行 `lupdate` 扫描 C++、头文件和 `.ui`，更新版本库中的 `translations/motedeck_zh_CN.ts`。以原版中文文案校对译文。普通构建只读取 `.ts`，通过 Qt 5 LinguistTools 的 `qt5_add_translation` 调用 `lrelease -nounfinished` 生成 `motedeck_zh_CN.qm`，随应用部署到可执行文件旁的 `translations/`。
3. 建议用 CMake 构建参数 `MOTEDECK_DEFAULT_LANGUAGE` 区分默认的 `zh_CN` 和英文验证构建 `en`。两者使用同一套代码。英文构建直接使用源文案，不额外维护英文翻译文件。运行时不读取系统语言来决定界面语言，不提供切换参数或偏好设置。
4. Widget 与 Service 分别从应用目录安装应用翻译，各自持有 `QTranslator` 至最后一个窗口或托盘销毁。Widget 先装所需的 Qt 标准控件翻译。Service 的原生菜单通过固定上下文提取和翻译。区分文件缺失与加载失败，记录资源名和结果，缺失内容回退到英文。发布检查对缺失、空白、未完成的有效译项或占位符不匹配报错。

## 通用控件与主题 · AC-04、AC-05

- 将 `styles/common.qss`、`styles/light.qss`、`styles/dark.qss` 通过 Qt 资源系统打包。公共表定义控件外观和尺寸规则，主题表补充颜色及状态差异。启动及主题变化时集中加载公共表和当前主题表，调用 `QApplication::setStyleSheet()`。加载失败保留上一次可用样式，首次失败时使用 Qt 默认样式并记日志。
- 以 [Tokens.qml](../../apps/windows/motedeck/src/motedeck/qml/Tokens.qml)、[CompactButton.qml](../../apps/windows/motedeck/src/motedeck/qml/CompactButton.qml)、[CompactTextField.qml](../../apps/windows/motedeck/src/motedeck/qml/CompactTextField.qml) 和 [SelectionComboBox.qml](../../apps/windows/motedeck/src/motedeck/qml/SelectionComboBox.qml) 为对照。按控件类型、语义属性及适用的伪状态复用规则。禁止依赖翻译后的显示文本选择样式。
- 布局管理器负责排版，按字体度量给英文文本留出空间。遥控器照片、热点及连线等特殊内容可用 `QPainter`。在相同 DPI 和状态下对照旧版检查设备页、按键编辑、弹窗及托盘。前两阶段用共享 QSS 的禁用状态显示“语音”导航，麦克风热点沿用原坐标并置灰。鼠标、焦点遍历和快捷键均不能激活两处入口。第三阶段再检查语音页和热点的交互。

## 函数与诊断 · AC-06 至 AC-08

- 信号槽优先连接到具名成员函数。短小的局部排序或查找可用 Lambda。跨线程、延迟执行及复杂分支使用具名函数，明确接收对象和退出时的清理顺序。
- Debug 与 Release 共用诊断实现。Qt 进程通过 `QLoggingCategory` 和 `qInstallMessageHandler` 接入。其他入口可直接使用公共日志接口。记录时间、级别、角色、模块、事件、结果及适用的错误码。用临时运行编号、请求编号和进程内递增序号串联因果关系。记录故障阶段、重试和恢复，不在硬件回调中阻塞写盘。前两阶段不探测语音服务，不将其缺席记为故障。第三阶段接入语音后沿用上述日志与隐私规则。
- 参考旧版 [logging_setup.py](../../apps/windows/motedeck/src/motedeck/logging_setup.py)，按用户和登录会话隔离在 `%LOCALAPPDATA%\MoteDeck\logs\cpp\` 下。Widget、Service、Receiver、Watchdog 各写一个固定角色文件，每个角色只由对应实例写入，写前检查是否需要轮转，单文件上限 512 KiB，保留一份备份。单组最多 8 个文件、4 MiB。每个活动登录会话一组。启动时核实旧组已无写入进程，对已结束的会话只保留最近一组，避免按进程 ID 无限新建文件。
- 写入前按事件字段白名单筛选，限制单条长度，高频事件汇总或限流。目录不可写时只向调试输出发送同样脱敏的记录，避免递归。对照[旧版日志导出](../../apps/windows/motedeck/src/motedeck/log_export.py)，仅导出指定角色当前和备份日志的脱敏副本，不扫描配置、事务备份、内存恢复记录、草稿或测试回放。

## 依赖与发布 · AC-09、AC-10

优先使用标准库、Qt Core / Gui / Widgets 和 Windows API。翻译工具仅用于构建，GoogleTest 仅用于测试。新增库或 Qt 模块时在对应功能的方案中写明用途、替代方案、版本、许可、传递依赖和预计增量。前两阶段构建和运行都不依赖语音专用库、音频端点或识别模型。第三阶段单独核对新增依赖和包体增量。

以相同架构、工具链、语言及打包方式比较 Release 产物。首个可运行包建立基线，之后记录新增文件及字节差值。检查必要的 DLL、Windows 平台插件、实际使用的图片插件、翻译资源与许可说明。剔除无关插件、语言包、测试程序、构建工具、调试库和符号文件，单独保留排障符号。用干净环境验证，防止开发机的 Qt 路径掩盖漏打包问题。
