# 六节点空地协同系统源码详解

本文对应仓库中的第一阶段仿真和第二阶段中文上位机。阅读时可以用每节的文件链接打开源码。时间、坐标和电量示例属于软件仿真。

## 1. 先认识系统的五层

| 层 | 它回答的问题 | 主要代码 |
| --- | --- | --- |
| 上位机 | 人在哪里发布任务、看状态、制造故障、导出数据？ | `dashboard/` |
| 仿真运行 | 六个节点怎么创建，仿真时钟怎么走，什么时候把节点关掉？ | `simulator/` |
| 通信 | 一条消息长什么样，什么时候送到，中途丢了怎么办？ | `communication/` |
| 节点与任务 | 我知道谁在线？我适合接这个任务吗？我有没有足够的票？ | `node_manager/`、`task_manager/` |
| 记录与设备 | 过程怎么保存？未来如何把 STM32 的字节变成软件消息？ | `storage/`、`hardware/` |

```mermaid
flowchart LR
    GUI["中文上位机"] -->|操作| Worker["后台实验会话"]
    CLI["命令行入口"] --> Engine["仿真引擎"]
    Worker --> Engine
    Engine -->|逐步推进时间| Nodes["六个独立的节点对象"]
    Nodes -->|发送 JSON| Bus["总线和模拟网络"]
    Bus -->|延迟投递| Nodes
    Nodes -->|查状态和算任务| Local["各节点自己的邻居表与任务表"]
    Engine -->|事件| DB["SQLite、日志、CSV"]
    Worker -->|快照| GUI
```

理解整个项目最重要的是区分**仿真器知道什么**和**节点知道什么**。仿真器能看到所有对象、知道哪条链路被切断，所以能做实验和监控。每个节点参与认领时，只使用自己的资料、任务表和收到的消息。上位机可以同时展示六个视角，但展示结果不会改变任何一票。所有节点当前运行在同一个 Python 进程，共用仿真时间轴。

## 2. 仓库根目录和软件入口

| 文件或目录 | 详细说明 |
| --- | --- |
| [根目录 README.md](README.md) | 原项目总体方案，讲平台任务、协作设想和系统设计。读它先理解项目背景。其平台命名、硬件规划与 Python 当前实验配置分别维护。 |
| [basic_thought.md](basic_thought.md) | 项目思路文档，解释为什么讨论对等通信、设备互相感知与自主分工。 |
| [frame.c](frame.c) | 原有 C 帧定义草稿。固定 16 字节，定义帧长、消息编号和结构体等。它与软件目前运行的 JSON 仿真信封是两套表示；嵌入式团队确认真实协议后，Python 适配器才能按约定解释字节。 |
| `.git/` | Git 保存提交、分支、远程仓库和暂存区的内部目录。 |
| `.vscode/` | 工作区编辑器配置。 `settings.json` 是编辑器设置；`launch.json` 是调试启动配置；`c_cpp_properties.json` 是 C/C++ 代码分析配置。 |
| [project/](project/) | 第一和第二阶段 Python 软件。这个目录存在独立的 README，进入它运行下面的命令。 |
| [project/run.bat](project/run.bat) | Windows 启动脚本。切到自己的目录，优先使用 `.venv`，随后尝试本机 Python，运行 `dashboard.main_window`。 |
| [project/main.py](project/main.py) | CLI 入口。解析场景、随机种子、网络覆盖参数、日志和导出路径；创建实验记录，运行场景后输出各节点的 JSON 结果。 |
| [project/requirements.txt](project/requirements.txt) | PySide6 Essentials 提供桌面控件，Matplotlib 画图，PySerial 接串口，Pytest 跑测试。Python 自带 `sqlite3`。 |
| [project/README.md](project/README.md) | 仿真启动、目录、协议字段、算法边界和实验场景。 |
| [project/DASHBOARD.md](project/DASHBOARD.md) | 上位机页面操作、架构、硬件接口和指标口径。 |
| [project/TEST_REPORT.md](project/TEST_REPORT.md) | 已有测试结果和场景实验记录。 |
| [project/.gitignore](project/.gitignore) | 定义本地生成内容的忽略规则。源码与说明可以进 Git，运行日志和数据库通过本地实验生成。 |

在 PowerShell 中运行：

```powershell
Set-Location D:\Drones\project
.\run.bat
python main.py --scenario single-outage --csv data/single-outage.csv
python -m pytest -q
```

后两条命令需要使用安装了项目依赖的 Python。如果用了虚拟环境，可以把 `python` 换成 `.\.venv\Scripts\python.exe`。

## 3. 配置和实验是怎样搭起来的

| 文件 | 读代码时关注什么 |
| --- | --- |
| [config/settings.py](project/config/settings.py) | `Settings` 集中保存仿真时间和算法参数。 `ROOT` 指到 Python 项目目录，文件路径从这里算。 |
| [config/node_config.json](project/config/node_config.json) | 六节点启动清单。每项有 ID、类型、能力、电量和二维坐标。001 到 004 是多旋翼，005 是固定翼中继配置，006 是地面节点。坐标、电量是合成初值。 |
| [simulator/simulation_engine.py](project/simulator/simulation_engine.py) | `Simulation.__init__()` 读清单、创建总线和六套节点对象，并把收件回调注册到总线。 `advance()` 每步先投递到期包，再让节点逐个运行，最后推进时钟。 `publish()`、`cancel()`、`power()`、`set_link()`、`partition()`、`heal()` 是实验操作入口。 |
| [simulator/simulated_node.py](project/simulator/simulated_node.py) | 在普通节点上加模拟电源开关。开机后重新加入和发心跳；对象仍保留序号、任务表和投票记录，模拟回到原成员身份。 |
| [simulator/scenario_runner.py](project/simulator/scenario_runner.py) | `SCENARIOS` 定义网络参数，`scenario_steps()` 定义每段要先做什么、再等多久。CLI 一次推进完整时间段，GUI 每次推进一小步，所以可以看见任务由发布到认领。 |

### 3.1 时间单位和默认值

| 参数 | 默认值 | 它控制什么 |
| --- | --- | --- |
| `tick` | 0.25 秒 | 仿真检查消息和推进节点的基本步长 |
| `heartbeat` | 1 秒 | 节点发心跳的默认间隔 |
| `suspect` / `offline` | 3 / 5 秒 | 距离最近有效心跳多久进入疑似失联或离线 |
| `ttl` | 8 秒 | 通用消息允许存活的时间 |
| `bid_window` / `claim_window` | 3 / 2 秒 | 每轮中发意向、发正式认领的阶段长度 |
| `lease_period` | 14 秒 | 一轮的完整长度，也是旧执行授权的最晚结束边界 |
| `distance_scale` | 100 | 距离扣分的尺度，和任务坐标使用相同的仿真长度单位 |
| `seed` | 42 | 网络随机数种子 |

投递延迟按每步检查。例如一包应在仿真第 1.10 秒到，步长为 0.25 秒时，通常会在第 1.25 秒被处理。消息有效期与认领租约是两个不同的计时：前者判断一条消息还能不能收，后者判断某轮授权还能不能执行。

## 4. 通信框架与心跳

| 文件 | 职责和入口 |
| --- | --- |
| [communication/message.py](project/communication/message.py) | `MessageType` 列消息类型，`Message` 定义统一信封。 `SensorData` 定义传感器 ID、种类、来源、时间、坐标系、测量内容和置信度；生成仿真载荷时附 `SIMULATION`。 |
| [communication/protocol.py](project/communication/protocol.py) | `encode()` 和 `decode()` 负责 JSON 与对象互转。 `Inbox.accept()` 检查版本、收件方、时间和重复。 `finite()` 还能供任务、节点资料验证使用。 |
| [communication/message_bus.py](project/communication/message_bus.py) | `send()` 记录一次发送，把每个目标的投递送入网络。 `deliver()` 取到期包，调用目标的接收回调，并记录接收或链路异常。 |
| [communication/network_simulator.py](project/communication/network_simulator.py) | `NetworkSettings` 校验延迟范围和概率。 `enqueue()` 先看链路是否可用，随后模拟随机丢包和重复，并按预计到达时间排队。 `due()` 到期时再检查一次链路。 |
| [communication/serial_transport.py](project/communication/serial_transport.py) | `open_serial()` 封装 PySerial；`SerialFraming` 声明帧接口。硬件模块复用串口打开函数，六节点之间通过模拟总线交换 JSON。 |

一条典型心跳的信封：

```json
{
  "protocol_version": 1,
  "msg_type": "HEARTBEAT",
  "src": "001",
  "dst": "ALL",
  "seq": 17,
  "timestamp": 4,
  "ttl": 8,
  "payload": {
    "node_type": "MULTIROTOR",
    "capabilities": ["COMM", "VISION", "RADAR"],
    "battery": 0.95,
    "position": [0, 0]
  }
}
```

- `seq` 是发送者自己的递增序号。001 和 002 都可以发第 17 号消息，所以去重键取 `(src, seq)`。
- `dst = ALL` 会让总线给其他节点分别安排投递。比如 002 收到了，003 的副本仍可能丢失。
- 第 4 秒发、有效期 8 秒的消息，接收时间达到第 12 秒就过期。带未来发送时间的包也会被拒收。
- 某条消息通过信封检查后，还要通过业务检查。例如心跳的电量应处于 0 到 1，过旧心跳也不能证明节点现在活跃。

### 4.1 各节点怎样判断彼此在线

| 文件 | 职责和入口 |
| --- | --- |
| [node_manager/node_state.py](project/node_manager/node_state.py) | `Profile` 是节点自身资料；`Peer` 是某个观察者眼中的另一个节点，含状态、最后心跳时间和已收到的序号；`NodeStatus` 定义四个状态。 |
| [node_manager/node_registry.py](project/node_manager/node_registry.py) | `NodeRegistry.receive()` 处理加入、心跳、资料更新和离开。 `transition()` 记录状态怎样变化、何时变化。序号保护使乱序资料无法盖掉较新的资料。 |
| [node_manager/heartbeat_manager.py](project/node_manager/heartbeat_manager.py) | `check_timeouts()` 比较当前时间和最后有效心跳时间，逐个更新邻居状态。 |
| [node_manager/node.py](project/node_manager/node.py) | 节点主类。构造自己的收件箱、邻居表、任务表和协调器。 `send()` 填信封；`receive()` 通过收件箱后按消息类型分流；`step()` 定期发包并推进本地算法。 `load_at()` 统计当前有效租约负载。 |

假设 006 最后一次看到 001 的有效心跳发送于第 8 秒，001 随后停止发包。到第 11 秒，006 将它标记为疑似失联；到第 13 秒，006 会确认离线。如果另一节点最后只收到了第 7 秒那一条，它会更早做出判断。**心跳体现的是每个观察者手里的证据**。GUI 左侧使用 006 的视角，节点详情同时显示模拟电源状态。

## 5. 任务算法逐步拆解

| 文件 | 职责和入口 |
| --- | --- |
| [task_manager/task.py](project/task_manager/task.py) | `Task` 定义任务 ID、发布者、目标、必要与偏好能力、发布时间、类型、优先级、截止时间和说明。 `Round` 保存一轮内收到的分数、认领、投票。 `TaskView` 是某节点自己的任务记录，含轮次、归属、前任、结果与未知标记。 |
| [task_manager/task_scorer.py](project/task_manager/task_scorer.py) | `score_task()` 先查能力，再算适配度。每个节点对自己执行这段逻辑。 |
| [task_manager/task_allocator.py](project/task_manager/task_allocator.py) | `best_candidate()` 按分数和 ID 排名。 `certified_owner()` 数已有票据，检查同一候选者是否超过成员数的一半。 |
| [task_manager/task_recovery.py](project/task_manager/task_recovery.py) | `epoch_at()` 和 `epoch_start()` 根据起始时间和租约周期计算轮次边界。重新评估的流程位于协调器。 |
| [task_manager/task_coordinator.py](project/task_manager/task_coordinator.py) | 核心状态机。 `register()` 存任务；`receive()` 收各类任务包；`step()` 推进竞标和租约；`advertise()` 重播已知任务、自己投过的票和已验证终态；`cancel()`、`finish()` 处理取消和执行结果。 |

### 5.1 第一道门槛是能力，过门槛才比较分数

必需能力必须都是节点实际配置能力的子集。比如任务要雷达和通信，节点只有通信，再高的电量也不会进入候选。通过门槛后：

```text
距离分 = max(0, 1 - 欧氏距离 / distance_scale)
电量分 = battery
能力分 = 命中的目标能力数 / 目标能力总数
负载分 = 1 / (1 + 当前本地活跃任务数)

目标能力 = 必需能力 与 偏好能力 的并集
目标能力为空时，能力分为 1
总分 = 0.4 × 距离分 + 0.3 × 电量分 + 0.2 × 能力分 + 0.1 × 负载分
```

数值例子：某节点距离目标 25 个仿真长度单位，电量 80%，必需能力齐全，必需与偏好能力合计四项且命中三项，本地已有一项活跃任务。四项分数分别是 0.75、0.8、0.75、0.5，总分是 **0.74**。代码把总分四舍五入到九位小数，同分时 ID 字典序较小的节点优先。GUI 中的优先级是任务元数据，当前权重公式只读上述四项。

### 5.2 从发布到执行的一轮

假设任务从第 2 秒开始：

| 仿真时间 | 发生什么 |
| --- | --- |
| `[2, 5)` | 节点收到任务定义，各自计算并广播 `TASK_BID`。全网接收情况可能不同。 |
| `[5, 7)` | 各节点按自己的意向表挑最高分。觉得自己是第一的节点发 `TASK_CLAIM`。由于看到的意向不同，可能有多个正式认领者。 |
| `[7, 16)` | 见证节点根据收到且与意向评分匹配的认领，选择候选者，各自最多投一票。候选者收到四个不同成员的同向 `TASK_ACK` 后才进入执行。 |
| `16` 秒起 | 第一轮授权截止。若任务没有确认终态，可以进入下一轮竞标。 |

同一轮内，任意两组各四个成员，在六个成员里至少重叠两个。如果两个候选人同时各有四票，重叠的成员就必须在同轮投给了两个人。现在的实现让成员保留同轮首次选择，仿真电源恢复也保留投票记录，所以两组并行授权在这些假设下无法同时成立。

认领过程还有两个重要约束。第一，意向和认领包对应特定轮次与发送时间窗口，迟到的旧轮认领无法覆盖新轮。第二，节点可能完全收不齐四票，比如网络正好被分成两个三节点区域。此时允许本轮停配，再等下一轮或网络恢复。这里实现的是**仿真条件下的互斥授权**。若搬到真实设备，需要另外解决时钟偏差、可靠身份、进程重启后的投票保存、成员变动和执行副作用。

### 5.3 掉线、重分配、取消、到期与完成

- **掉线检测**由各节点自己的心跳表做出。观察到执行者离线时，协调器可把任务标记为重新评估、执行结果未知。无人知道它掉线前做了多少，所以不能单凭失联判定失败。
- **重分配**依靠下一轮的评分、认领和投票。假设 001 执行中掉电，旧租约边界到来前，其他节点仍需等时间。下一轮四票授权形成后，若 002 接到任务，日志会记录前任 001 和新归属 002。
- **恢复**会重新发加入和心跳，同时接收任务定义、投票或结果的周期重播。任务完成结果需要与当时的租约票据匹配。极端丢包下，尚未同步的结果仍可能使下一轮重做，所以执行动作应设计成可重试。
- **取消**由发布者在任务定义里广播取消标记。收到并接受后节点停止该任务。被隔离的一侧在收到取消前，依据自己的有效租约和截止时间运行；界面可以看到不同节点的状态。
- **截止**是绝对仿真时间。GUI 输入“发布后多少秒”，后台换算成绝对值。到期的节点停止评分和执行；已经在有效期限内产生的结果仍可以在验证后传播。
- **完成和明确失败**由持有有效租约的执行节点上报。普通场景主要演示执行状态，代码可调用 `node.tasks.finish(task_id, sim.now)` 来提交完成，或传 `success=False` 上报失败。

## 6. 中文上位机如何与后台配合

| 文件 | 详细说明 |
| --- | --- |
| [dashboard/main_window.py](project/dashboard/main_window.py) | 负责 Qt 主窗口、顶栏、节点表、链路矩阵、任务表、事件检索和各页布局。把按钮动作通过信号提交给后台，再用 `refresh()` 消费快照。UI 中的在线 / 离线统计采用 006 邻居视角。 |
| [dashboard/panels.py](project/dashboard/panels.py) | 放可复用表格助手、数值控件、任务表单 `TaskForm`、Matplotlib 统计区域 `StatsPanel`，以及状态和事件的中文映射。 |
| [dashboard/worker.py](project/dashboard/worker.py) | Qt 后台工作对象。定时推进仿真，并处理启动、暂停、控制链路、发布、取消、保存、导出和扫描。数据库由工作线程打开和关闭，窗口关闭时通过退出信号收尾。 |
| [dashboard/session.py](project/dashboard/session.py) | 一次实验的运行容器。连接场景、仿真、事件日志和数据库；累计计数、故障检测时间、换人时延、上线采样等；`snapshot()` 整理节点、任务、网络和统计数据。 |

点击「创建并发布」的过程：表单取值 → 主窗口发 `publish` 命令 → 工作线程补齐截止时间 → 仿真引擎调用发布节点 → 总线传任务定义 → 节点自己评分投票 → 会话收集事件 → GUI 刷新。耗时的 SQLite 写入和导出在工作线程中进行，避免界面的事件处理跟着等待磁盘。

## 7. 硬件串口接入点

| 文件 | 详细说明 |
| --- | --- |
| [hardware/device_config.json](project/hardware/device_config.json) | 记录 STM32、E22、E34 待确认项目。`null` 表示未知，分别保留波特率、帧格式、验证规则、工作模式、接线与空中配置。 |
| [hardware/serial_manager.py](project/hardware/serial_manager.py) | 扫描 COM 口，使用显式提供的 `SerialSettings` 打开和关闭，读写原始字节，处理未打开或写入不完整。 |
| [hardware/serial_protocol.py](project/hardware/serial_protocol.py) | `SerialProtocol.feed()` 把新收到的字节与上次未处理尾部合在一起，调用 `FrameRules` 拆帧，缓存剩余字节，并将完整帧交给解码函数。接口还设置了半帧缓存上限。 |
| [hardware/hardware_adapter.py](project/hardware/hardware_adapter.py) | 组合串口管理、帧处理和验证函数。连接打开后进入 `VERIFYING`，收到符合验证规则的消息才进入 `CONNECTED`，串口 I/O 断开会清理资源并报告。 |

例如第一次只读到了半帧，串口管理层只负责交还原始字节，协议层负责把它保住；第二次字节到了，协议层判定帧何时完整，适配器才有机会用消息做验证。当前 GUI 可以扫描端口。真实 STM32 帧、硬件握手和雷达、视觉原始格式需要实测确认。感知页无设备输入时显示「暂无设备数据」。

## 8. 数据文件、日志和统计从哪里来

| 文件或位置 | 用途 |
| --- | --- |
| [storage/database.py](project/storage/database.py) | 创建 `experiments` 和 `events` 表。每场实验一行、每个事件一行，使用 `run_id` 关联。CSV 导出时也带上实验来源、启动 UTC 和仿真秒。 |
| [storage/experiment_logger.py](project/storage/experiment_logger.py) | 把同一事件送到数据库和 Python Logging。高频事件可以按调试级别写日志，SQLite 保存完整事件。 |
| [project/data/](project/data/) | 运行结果。常见文件有 `experiments.sqlite3`、`single-outage.csv` 和 `competition.csv`，会随本地实验生成。 |
| [project/logs/](project/logs/) | 文本日志。命令行常写 `simulation.log`，GUI 常写 `dashboard.log`。 |
| `data/.gitkeep`、`logs/.gitkeep` | 空占位文件，让 Git 保留空目录。 |
| `.venv/`、`.deps/`、`.gui-deps/` | 本机环境和依赖安装位置。交付依赖以 `requirements.txt` 为准。 |
| `__pycache__/`、`.pytest_cache/` | Python 和 Pytest 生成的缓存。 |

看图表时留意统计口径：

- 在线曲线按仿真秒采样，使用节点本机状态；顶栏采用 006 观察口径。掉电发生到心跳超时之间，两个数字可能不同。
- 发送量按一次发送动作计数，接收量按交付计数。同一广播可以对应多个接收事件，网络副本也会增加接收量。
- 随机丢包率为 `packet_loss / (delivery_attempt - link_unavailable)`，把本来就不可达的投递单列。瞬间发生在传输途中的断链有独立事件。
- 认领成功率看有正式认领的轮次中，有多少形成执行者。重复认领计数按一轮内不同候选者数减一计算。
- 故障检测时延从模拟掉电到首个观察者判离线。重分配时延从掉电到日志记录新归属。当前没有 RTT 测量样本。

## 9. 测试文件分别兜住什么风险

| 文件 | 检查重点 |
| --- | --- |
| [tests/test_message.py](project/tests/test_message.py) | JSON 往返、错误信封、错误收件人、重复、未来或过期消息，以及传感器仿真标签。 |
| [tests/test_network.py](project/tests/test_network.py) | 九个内置场景、实际出现的随机丢包与重复、投递延迟、竞争中的多候选，以及完全丢包时不自行授权。 |
| [tests/test_node_state.py](project/tests/test_node_state.py) | 六套状态独立，能互相发现，过时资料无法覆盖最新值。 |
| [tests/test_heartbeat.py](project/tests/test_heartbeat.py) | 掉电后疑似失联、离线和恢复三个时段。 |
| [tests/test_task_scorer.py](project/tests/test_task_scorer.py) | 核对加权公式，缺必要能力时拒绝。 |
| [tests/test_task_allocator.py](project/tests/test_task_allocator.py) | 同分裁决、四票门槛、多数集合重叠、无资格节点时停配、任务终态同步。 |
| [tests/test_task_recovery.py](project/tests/test_task_recovery.py) | 等旧租约失效再换人、旧轮次认领无效、分区中新旧执行者互斥、过期结果不能提交。 |
| [tests/test_storage.py](project/tests/test_storage.py) | 通过 CLI 真跑一次实验，验证日志、SQLite、CSV 和来源标签。 |
| [tests/test_dashboard.py](project/tests/test_dashboard.py) | 检查 GUI 实验统计、导出、分区取消、截止时间，并实际运行离屏 Qt 窗口验证发布、掉电、恢复和退出。 |
| [tests/test_hardware.py](project/tests/test_hardware.py) | 使用测试串口对象验证分片、握手状态和断开清理。测试帧只用于单元测试。 |

## 10. 按问题找代码

| 想弄明白或调整的事 | 从哪里开始 |
| --- | --- |
| 六个节点在哪建立、怎样接线？ | `Simulation.__init__()` → `MessageBus.receivers` |
| 谁负责发心跳，谁判断过期？ | `Node.step()` → `Inbox.accept()` → `NodeRegistry.receive()` → `check_timeouts()` |
| 怎么改任务评分或平局规则？ | `score_task()` → `best_candidate()` → 对应评分与认领测试 |
| 为什么显示两个候选，只有一个节点执行？ | `TaskCoordinator.step()` → `certified_owner()` → 任务详情里的每节点投票 |
| 为什么掉电后几秒没有立刻换人？ | `heartbeat_manager.py` 的超时 → `epoch_at()` 的旧租约边界 → 下一轮授权 |
| 为什么点按钮没有马上更新？ | `MainWindow.send()` → `Worker.dispatch()` → `Session.snapshot()` → `MainWindow.refresh()` |
| 真串口的帧格式在哪里接？ | `hardware/serial_protocol.py` 的 `FrameRules` → `hardware/hardware_adapter.py` 的验证流程 |
| 想查某次任务到底发生了什么？ | 先按 `run_id` 定位实验，再按任务 ID 检索 `task_bid`、`task_claim`、`task_vote`、`task_state`、`task_reassigned` |

第一次读源码可以先跟一条心跳走完，再跟一条任务走完。心跳让你看清节点怎样建立彼此的认知；任务让你看清节点怎样基于这些本地信息形成执行授权。最后回来看 GUI 和 SQLite，就能理解界面上的每一列和实验表里的每一条记录来自哪里。
