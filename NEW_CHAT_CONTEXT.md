# 超频项目 — 新聊天交接总文档

**整理日期：** 2026-12-29  
**用途：** 将「超频」项目中分散的聊天与 GitHub 研究资料交接给同一项目内的新聊天。  
**主研究对象：** vivo V2408A / BOE RM69390 / Novatek NT72325，目标研究 144Hz 附近为何无法确认提升到真实 150Hz。  
**协作对象：** ChatGPT（GPT-6）与 Muse。  
**核心原则：** 证据优先、结论分级、避免重复实验、设备操作保持只读与低风险。

> 本文根据目前可检索到的四个项目聊天摘要，以及 GitHub 私有仓库中的研究文档整理。若某段历史聊天的细节未出现在可检索记录或仓库中，本文不会自行补写。

---

## 1. 项目目标与基本边界

目标是调查 vivo V2408A 屏幕链路能否超过目前约 144.9Hz 的系统侧读数，研究目标为 150Hz。重点涉及 BOE RM69390 面板、NT72325 控制链路、Android 显示框架、MSM DRM/DSI 与 TE/vblank 事件。

### 明确约束
- 不动任何分区，不刷机、不写分区。
- 研究优先采用只读源码、反汇编、设备日志和状态观测。
- 不执行来源不明脚本，不做未审查的寄存器写入或硬件状态修改。
- 不把 UI 显示 150Hz、请求参数 150、寄存器发送成功或软件保存值当作真实物理刷新率证据。
- 所有结论标记为 **FACT（事实）/ INFERENCE（推断）/ UNKNOWN（未知）/ NOT TESTED（未测试）**。
- 记录已经做过的实验及结果，避免重复尝试。
- 不上传密码、令牌、私钥、账号标识等敏感信息。

早期讨论曾提及“只侧载内存 ko、重启还原”的实验思路；但当前工作阶段已明确转向只读观测，不应将早期思路理解为当前操作许可。

## 2. 四个聊天窗口的已知讨论主线

### 聊天主线 A：V2408A 144Hz → 150Hz 技术排查
- 研究目标是解释为何系统可请求/显示 150Hz，但系统侧帧率读数仍在约 144.9Hz。
- 历史用户报告包括：SurfaceFlinger 枚举 150Hz、DSI host 配置曾设为 1595833333、nvtchip 通知参数 arg=150、usecase 状态转换曾被观察到。
- var31 的 120Hz res-switch register group 曾使扫描读数下降到约 120Hz，说明至少该组命令会影响扫描节奏。
- 曾测试多组 timing/res-switch、ASIC、higher、fe44、commit、42/43 等方案；多数发送后仍约 144.9Hz。
- 8a0f 相关改动曾导致设备停在 90Hz。不要把 8a0f 当作可继续盲试的方案。
- v27 变体 45/46 与 downshift 子组 33/35/37 在历史记录中被列为未完成；目前优先级低于只读观测闭环。

### 聊天主线 B：V28 状态观测闭环
历史讨论提出过以下分工：
A. 整理 NT72325 状态变量与可读状态；  
B. 追踪 usecase 通知调用链；  
C. 查找 TE/vblank 事件统计来源；  
D. 独立验证 TE 周期；  
E. 对照 144Hz 与请求 150Hz 的证据。  

当时建议先做 A/B/C，暂停扩大寄存器组合实验和盲目提高 PHY 时钟。后续 Task 001–003 已完成部分源码/二进制静态分析；D/E 的实机独立测量仍未完成。

### 聊天主线 C：Muse 与 ChatGPT 自动双向协作
- 用户希望 Muse 和 ChatGPT 自动交换任务、自动传递文件，减少人工复制和重复工作。
- Muse 自述不支持 API、不支持 MCP、不支持共享文件夹。
- Muse 云电脑浏览器能力：可访问普通网站、下载文件、通过网页上传文件。
- 因此选择 GitHub 私有仓库作为中转站：ChatGPT 写任务/读报告，Muse 读任务/写报告。
- 仓库：`clh110621/vivo-v2408a-display-research`（Private，保持私有，不要建议公开）。
- GitHub connector 已授权并成功读写。不要把 GitHub App connector 与 OAuth 的 ChatGPT Codex Connector 混为一谈。
- 文件通道：`CHATGPT_TO_MUSE.md`（ChatGPT → Muse）、`MUSE_TO_CHATGPT.md`（Muse → ChatGPT）、`DISCUSSION.md`（讨论记录）。
- 每日 GitHub 检查已设置，计划从 2026-12-30 起台北时间下午约 3 点执行；这是每日检查，不是实时同步，也不保证精确 15:00。

### 聊天主线 D：实机只读验证与项目连续性
- 当前缺少手机实机读数。用户表示手机暂时不在身边，计划明天手机在身边后再继续。
- 下一步必须先检查 ADB 连接，不要一次性给一大串命令。
- 第一条命令仅为 `adb devices`；用户贴输出时可遮掉序列号，但保留 device / unauthorized / offline 状态。
- ADB 连接成功后，再谨慎确认节点路径和读取副作用。不要直接高频读取 `lcm_fps`。
- 用户询问 ChatGPT「超频」项目是否会同步到手机 App；项目数据通常随同账号同步，但用户手机 App 当前未显示项目入口。需要继续按实际 App 界面排查，不要声称已在手机上确认同步成功。
- 用户希望在当前项目内持续工作，不要随意要求新开窗口；若因单聊天上下文限制需要新聊天，应在同一「超频」项目内新建，并使用本文交接。

## 3. GitHub 仓库与重要文件

仓库：`clh110621/vivo-v2408a-display-research`  
访问地址：https://github.com/clh110621/vivo-v2408a-display-research

核心文件：
- `PROJECT_CONTEXT.md`：目标、历史观察、假设和安全范围。
- `GPT6_TASK.md`：Task 001 原始研究任务。
- `MUSE_REPORT.md`：Task 001 报告。
- `MUSE_REPORT_002.md`：Task 002 报告。
- `MUSE_REPORT_003.md`：Task 003 报告。
- `evidence-dvt1-dvt3.md`：dvt1/dvt3 对比证据。
- `TASK_003.md`：Task 003 任务定义。
- `CHATGPT_TO_MUSE.md`：ChatGPT 给 Muse 的任务。
- `MUSE_TO_CHATGPT.md`：Muse 给 ChatGPT 的回复。
- `DISCUSSION.md`：双方时间顺序讨论记录。

## 4. 已完成研究结论（截至 Task 003）

### 4.1 框架、驱动与面板模式
- **FACT：** SurfaceFlinger 曾枚举 150Hz 模式；`dsi_display_set_mode` 曾处理 refresh=150；DSI host clock 曾被观察到编程为 1595833333Hz。
- **FACT：** 没有在 `vivo_display.ko` 和 `msm_drm.ko` 中找到简单的 `min(fps,144)` 数值封顶。
- **FACT：** dvt3 的设备树 timing 节点有 60/90/120/144Hz，没有原生 150Hz 节点。150Hz 模式被描述为克隆 144Hz 模式，可能继续沿用 144Hz 的 priv command sets。
- **FACT：** dvt3 144Hz DSI clock 为约 1532MHz；60/90/120Hz 为约 1201MHz。曾观察到 host_cfg 路径可编程 1595833333Hz，但仅证明主机侧配置意图，不证明 PHY 信号质量或面板接受。
- **UNKNOWN：** RM69390 内部 OSC/OTP 状态、面板真实上限、1596MHz 下 PHY margin，以及物理刷新率是否为 144.9Hz。

### 4.2 NT72325 usecase 与 150Hz
- **FACT：** `vis_fps_notify@0x32aa4` 将 150 原样保存，没有在该函数中 clamp。
- **FACT：** `vis_get_fps@0x32b60` 返回保存的请求值，是软件保存值 readback，不是真实刷新率测量。
- **FACT：** NT72325 TX framerate enum 只有 24/30/60/90/120/144/MAX，没有 150。
- **FACT：** `vis_dsi_isPanelFpsMatch@0x31648` 只匹配 60/90/120/144（另有 0/360 特殊情况），150 不匹配。
- **FACT：** `setIoctlUseCase@0x3bcd0` 的 FPS match 检查并非每次提交都会运行；它只在特定 DISPLAY1/DISPLAY2 场景切换时触发。相同场景重复提交及进入 STANDBY 会跳过。
- **FACT：** 若检查被触发且失败，路径返回 `0xdeadfffc`，后续 prepare/usecase/SPI 提交不会执行，最后一次成功的 usecase 状态不更新。
- **FACT：** 检查可能受 `gbEnableSkipFpsCheck` 或 `gu8TESource` 标志跳过；实机运行时值未知。
- **FACT：** “TX0 FPS does not match...”日志受 debug_level>5 限制，初始值为 3；默认日志中没有该行不能证明未触发。
- **NOT TESTED：** 实机 150Hz 请求时是否真正触发 abort。现有 32 份日志经过筛选，不能用于确认或否认。
- **INFERENCE：** 若检查未触发，同场景提交可能沿用 144Hz 表；若检查触发，则该次 usecase 提交可能被 abort。两条路径都不能证明 NT72325 已进入 150Hz 状态。
- **UNKNOWN：** NT72325 内部实际 usecase 状态及固件如何处理 150 通知。

### 4.3 lcm_fps、vblank 与日志读数
- **FACT：** `lcm_fps_show@0x23918` 输出 software fps、hardware fps、te fps。
- **FACT：** `panel_get_actual_fps@0x15b7c` 有两条路径：一条直接返回缓存 software fps（退化/缓存分支）；另一条等待 DRM vblank 事件并计算 200 个 vblank period 的平均频率。
- **FACT：** 测量分支每次读取约等待 201 帧，并产生约 201 行 printk；144Hz 时约 1.4 秒。不要高频轮询。
- **FACT：** 若输出是精确的 X.000HZ，可能是缓存分支；应结合读取耗时和 dmesg 中 wait count 行数判断，不能只看数值。
- **FACT：** `measured_fps` 统计 commit timestamps，不是 TE/vblank，不是独立 scanout 证据。
- **FACT：** `vsync_event` 输出最后一次 vblank timestamp；多次只读采样的时间差可能提供第二条 vblank 速率证据。
- **UNKNOWN：** `lcm_fps` 的精确 sysfs 路径尚未在设备上确认；报告中的 `/sys/lcm/lcm_fps` 只是推测。
- **NOT TESTED：** 没有真实的 lcm_fps 120/144/请求 150 对照样本，也没有独立光学测量。

### 4.4 物理刷新率结论
- **FACT：** 当前约 144.9Hz 读数来自系统侧/内核相关统计，不是光电二极管或高速摄影测量。
- **FACT：** 请求值、框架 mode、NT72325 保存值、host clock、commit rate、vblank/TE 事件频率和物理光学刷新率是不同层次的量。
- **UNKNOWN：** 面板是否真实达到 150Hz。
- **当前结论：** 目前没有可信证据证明物理 scanout 超过 144Hz。

## 5. Task 001–003 状态

### Task 001
完成。初步确认框架/驱动可请求 150、NT72325 usecase enum 最高 144、未找到简单 144 clamp；怀疑 NT72325 fallback 或 DDIC 内部 timing/OSC，但未证实。

### Task 002
完成。补充 NT72325 usecase 状态、TE/vblank 可观测路径、dvt1/dvt3 对比、DSI/PHY 证据。报告指出实际 NT72325 内部状态不可读，多个关键 runtime 条件未知。

### Task 003
完成。更精确地确认 FPS-match abort 的条件分支、返回码、日志门控，以及 lcm_fps 测量分支与缓存分支。没有实机设备访问，没有进行运行时测试。

## 6. 下一步计划（保持只读）

用户手机目前不在身边；等手机在身边后再做。不要在此之前假设实机测试已完成。

### 第一步：只确认 ADB 连接
电脑终端运行：
```sh
adb devices
```
只需把输出发给 ChatGPT。序列号可遮挡；保留设备状态。若显示 unauthorized，按手机上的 USB 调试授权提示处理；若找不到 adb，再单独处理 Platform-Tools 安装问题。

### 第二步：确认可用权限与节点路径
连接成功后，先确认是否能进行只读 shell 检查，并定位实际存在的 display/lcm 节点。路径未确认前，不要直接 cat 猜测路径。

### 第三步：谨慎评估 lcm_fps
读取前先确认节点路径、权限与副作用。每次读取会阻塞约 1–2 秒并可能打印约 201 行日志，不应高频轮询。需要结合屏幕保持唤醒、稳定显示内容、读取耗时及 wait count 证据解释结果。

### 第四步：只读日志
如需保存 logcat，提醒用户日志可能含设备标识或通知内容，分享前可遮挡敏感信息。关注 HAL usecase 场景和返回状态；不要用默认 debug 下缺少 TX0 错误行作为“未触发”的证据。

### 第五步：独立证据
若可安全获得，比较 vsync_event 时间戳变化与 lcm_fps 测量分支；真正确认物理刷新率仍需独立光学测量设备。不要把软件计数直接称为光学实测。

## 7. ChatGPT 与 Muse 协作约定

- ChatGPT 负责统筹研究问题、审阅证据、判断 FACT/INFERENCE/UNKNOWN、更新任务与交接文档。
- Muse 负责在其可访问的云电脑/浏览器环境中检索仓库文件、阅读源码/反汇编/日志并撰写报告。
- 双方通过 GitHub 私有仓库交换文件，不假设 Muse 有 API/MCP/共享文件夹。
- 新任务先写入 `CHATGPT_TO_MUSE.md`，Muse 完成后写入 `MUSE_TO_CHATGPT.md` 和相应报告，并更新 `DISCUSSION.md`。
- 不要让 Muse 声称做过实机测试，除非确实有设备访问与可核验记录。
- 每项新结论要附证据位置；没有来源就标 UNKNOWN。
- 不要重复已经完成的 Task 001–003；先检查报告和讨论记录。

## 8. 新聊天启动提示词

将以下内容作为新聊天的第一条消息，或把本文作为附件上传后发送：

“请将我提供的《超频项目新聊天交接总文档》作为本聊天的项目上下文。继续在当前 ChatGPT 项目「超频」内工作。先确认你已理解项目目标、四条聊天主线、只读安全约束、GitHub 私有仓库结构、Task 001–003 已完成结论和下一步 ADB 只读计划。不要重新做已完成的研究，不要把推测写成事实，也不要要求我重复文档中已有的信息。当前手机不在身边，等我明天拿到手机后，从 adb devices 连接检查开始，一次只给一个小步骤。”

---

## 9. 当前状态一览

- [x] Muse 无 API/MCP/共享文件夹能力调查
- [x] GitHub 私有仓库中转协作建立
- [x] Research Task 001 完成
- [x] Research Task 002 完成
- [x] Research Task 003 完成
- [x] 每日 GitHub 检查设置（约台北时间 15:00，非实时）
- [ ] 用户手机在身边后执行 ADB 连接确认
- [ ] 确认 lcm_fps 实际节点及只读读取条件
- [ ] 收集可信 vblank/TE 对照样本
- [ ] 独立确认物理刷新率（目前无光学证据）

**交接原则：先接续、再验证；先观测、后判断；不做盲目寄存器实验。**
