# 固件源码逐文件说明

## 目录为什么独立

仓库的 project 是电脑端 Python 上位机和仿真，firmware 是单片机端 C 和主机验证。分开后，Cube 构建只选择固件文件，Python 依赖由电脑工程单独管理。两侧通过 README 中的字节格式和回包样例对齐。

## 文件地图

| 文件 | 职责 |
| --- | --- |
| [README.md](README.md) | 启动与联调步骤、Cube 接入方式、协议字段和可逐字节对比的示例。 |
| [explain.md](explain.md) | 本文，说明模块关系、设计依据和测试边界。 |
| [.gitignore](.gitignore) | 忽略本机编译生成的 build 目录。 |
| [config/hardware.md](config/hardware.md) | 附件里已经确定的板卡和模块数据，也记录哪些值属于 Cube 工程的配置。 |
| [include/frame.h](include/frame.h) | 声明消息类型、内存里的 Frame、解析器状态及公开编解码函数。 |
| [src/frame.c](src/frame.c) | 将 Frame 拆成约定顺序的十个字节，计算 CRC，逐字节在输入流中寻找合法帧。 |
| [include/bench_node.h](include/bench_node.h) | 声明节点状态、发送回调、初始化、时间推进和接收入口。 |
| [src/bench_node.c](src/bench_node.c) | 定期产生心跳；接受来自电脑、目标为本机的 PING 并回复 PONG；累计发送错误。 |
| [platform/stm32f4_uart.h](platform/stm32f4_uart.h) | 定义台架适配器的 UART 句柄、收发错误计数和接口。 |
| [platform/stm32f4_uart.c](platform/stm32f4_uart.c) | 用 HAL 读写 UART 和获取 tick，把真实外设接到同一套 C 节点逻辑。 |
| [tests/test_bench.c](tests/test_bench.c) | 模拟端口，捕获节点发出的字节，与固定期望帧比对，也测试错误情况。 |
| [test.ps1](test.ps1) | 用 GCC 编译主机测试程序，运行后返回通过或失败的退出状态。 |
| `build/test_bench.exe` | 执行 test.ps1 后生成的主机程序。 |

## 从一条请求看流程

电脑把 PING 交给串口驱动。单片机端 HAL 读到字节后，`bench_node_receive()` 逐字节喂给 `frame_feed()`。解析器首先找 A5 5A，同步后积累到十字节，再校验版本、消息类型和 CRC。

一个串口读取批次可能只是半帧，两个帧也可能紧接着到。解析器保存已经看过的字节。候选帧校验失败时，它在当前缓冲内继续找下一处同步头，也保留末尾可能是下一帧首字节的 A5，所以前一帧截断时仍可识别后一条完整请求。CRC 用来发现传输损坏。

节点检查来源为电脑、目标为自己、类型为 PING，才产生 PONG。同一序号留给电脑匹配请求。主动心跳有独立递增序号。线上字段按字节显式写入，结构体在不同编译器中的对齐不会改变帧格式。

## 心跳和测试思路

`bench_node_tick()` 以内存中的上次心跳时间和当前毫秒数做无符号减法。毫秒计数从最大值回到 0 时，减法仍能算出足够短的实际间隔。序号用 16 位整数，达到最大值后自然回到 0。HAL 层使用这一套逻辑，PC 测试用可控的时间和发送回调复现边界。

当前验证的是台架心跳与双向字节协议。真实板子的时钟、UART 引脚、USB CDC、供电和无线参数要通过 Cube 工程与实机验证。后续做自主认领时，建议把评分作为独立 C 模块，用同一组 Python 输入比较分数和排序，再接入投票与租约。
