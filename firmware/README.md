# STM32 C 固件第一步

适用于附件指定的天星 STM32F407VGT6-PRO 联调。当前交付包含 C 心跳、PING/PONG、固定长帧编解码、坏帧和半帧恢复，以及 STM32CubeF4 HAL UART 适配入口。电脑端继续使用相邻的 Python 工程。已确认的电气和模块参数见 [硬件资料](config/hardware.md)，代码逐文件说明见 [explain.md](explain.md)。

## 在电脑上验证

PowerShell 进入 firmware，确保 GCC 在 PATH 中，执行：

```powershell
.\test.ps1
```

主机测试使用测试发送回调代替真实端口。它覆盖标准 CRC 检查值、黄金帧、噪声、坏帧、分片、连帧、错误地址、心跳边界、计时与序号回绕及发送失败。

## 接入 STM32CubeIDE 工程

1. 用实际硬件对应的 STM32Cube 项目，启用电脑侧 UART。依据同版板卡引脚表选引脚，双方明确波特率、数据位、停止位、校验和流控。这里的二进制帧使用完整八位字节。
2. 将 `src/frame.c`、`src/bench_node.c` 和 `platform/stm32f4_uart.c` 加入固件构建，并将 `include` 和 `platform` 放入头文件搜索路径。HAL UART 模块由 Cube 工程提供。
3. 在 Cube 生成的 `main.c` 中，包含 `stm32f4_uart.h`。声明静态 `Stm32Bench bench`。在时钟与实际 UART 初始化后调用 `stm32_bench_init(&bench, &电脑侧UART句柄, 1, 1000, 发送超时毫秒)`。检查返回值。在主循环中调用 `stm32_bench_poll(&bench)`。句柄和超时使用项目实际值。节点 ID 1 和 1000 ms 是联调软件参数。
4. 编译烧录，通过匹配电平的 USB 转 UART 接到电脑，按板卡资料核对 TX/RX 和共地。板载 USB DEVICE 若采用 USB CDC，需要提供与 UART 适配并列的 CDC 收发层。
5. 从 [Python 串口工具](../project/hardware/serial_probe.py) 的 `probe --help` 查看命令，把实际串口参数传进去。先只监听心跳，再通过 `--send-hex` 发下方 PING，核对 PONG 的地址和序号。

## 第一条实机回包

| 数据 | 节点 001 示例 |
| --- | --- |
| 电脑发送 PING | `A5 5A 01 02 00 01 34 12 21 C3` |
| 节点回复 PONG | `A5 5A 01 03 01 00 34 12 F4 28` |
| 节点的首条心跳 | `A5 5A 01 01 01 00 01 00 64 A4` |

线上的 10 字节联调帧由本项目定义。偏移 0–1 同步字、2 版本、3 类型、4 来源、5 目标、6–7 小端序号、8–9 小端 CRC。CRC-16/IBM-3740 覆盖偏移 2–7（多项式 0x1021、初值 0xFFFF、无反射、无输出异或）。电脑 ID 为 0，测试节点 ID 为 1–6。PONG 原样返回 PING 的序号，便于把请求和响应配对。

当前 HAL 适配针对低频台架轮询，接入实机前需要实际 Cube 工程的外设初始化和板上收发验证。增加持续通信负载时可改为 UART 中断或 DMA 接收。无线组网、任务移植和 Python GUI 正式硬件握手属于后续里程碑。
