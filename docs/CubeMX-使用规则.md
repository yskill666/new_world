# 这个工程的 CubeMX 使用规则（边抄边学专用）

## 0. 先认清四层结构

| 层 | 路径 | 谁来写 | 重新 Generate Code 之后 |
|---|---|---|---|
| 配置 | `New_world.ioc` | 你 | **唯一真相**，不会被覆盖 |
| 生成代码 | `Core/Src/*.c`、`Core/Inc/*.h`、`cmake/stm32cubemx/` | CubeMX | 会被覆盖 |
| USER CODE 区 | 上面那些文件里 `/* USER CODE BEGIN X */ … /* USER CODE END X */` | 你 | **保留** |
| 自己的模块 | `task/`、`bsp/`、`component/`、`calculate/`、`modules/`、`SEGGER/` | 你 | CubeMX 根本不碰 |

一句话规则：**除了 USER CODE 区和自己的模块目录，别的地方手改都会消失。**

---

## 1. 任务函数名必须一字不差（本工程踩过的坑）

CubeMX 在 `Core/Src/freertos.c` 里生成：

```c
__weak void RTT_task(void *argument) { for(;;) { osDelay(1); } }   /* 空壳 */
RTT_taskHandle = osThreadNew(RTT_task, NULL, &RTT_task_attributes);
```

`__weak` = 弱符号。你在别处写了**同名**函数，链接器就优先用你的。
但 C 区分大小写：`RTT_Task` ≠ `RTT_task` —— 你的实现成了没人调用的野函数，
还会被 `-Wl,--gc-sections` 整段删掉（连它调用的 SEGGER RTT 一起删）。

自检命令：

```powershell
arm-none-eabi-nm build/Debug/New_world.elf | Select-String RTT_task
```

- `T RTT_task` → 正确，强符号，你的代码在跑
- 只有 `W RTT_task` → 你又被 CubeMX 的空壳接管了，改名字去

---

## 2. 任务栈和优先级在哪里改

**正确姿势**：CubeMX GUI → `FreeRTOS` → *Tasks and Queues* → 双击任务 → *Stack Size*。

单位是**字（word）**：`128` = 512 字节，`256` = 1 KB。

不想开 GUI，也可以直接改 `.ioc`：

```
FREERTOS.Tasks01=defaultTask1,25,128,StartDefaultTask,Default,NULL,Dynamic,NULL,NULL;RTT_task,8,256,StartTask02,Default,NULL,Dynamic,NULL,NULL
                 └─任务名──┘└优先级┘└栈┘└─入口函数────┘                              └─任务名──┘└优先级┘└栈┘
```

两个坑：

1. 这里的**优先级是 CMSIS-RTOS2 的 osPriority**，不是 FreeRTOS 的 0~55：
   `8 = osPriorityLow`，`24 = osPriorityNormal`，`25 = osPriorityNormal1`。
2. 单位不一致：`.ioc` 填的是**字**，而 `osThreadNew` 的 `.stack_size` 是**字节**。
   本工程 `RTT_task` 已从 128 字（512B）提到 256 字（1KB），因为
   `SEGGER_RTT_printf → vprintf → _PrintInt` 调用链实测约 320 B，加中断上下文后 512 B 太紧。

改完 `.ioc` 后，`freertos.c` 里那两处也要同步（或直接重新 Generate Code），
否则你改的只是配置文件，固件还是按旧值跑。

---

## 3. 加一个新的应用任务（三步，不用碰生成代码）

1. 建目录 `task/XXX_task/`，写 `XXX_task.c` / `XXX_task.h`，函数名 `void XXX_task(void *argument)`；
2. 在 `task/CMakeLists.txt` 里加 `target_sources(...)` 和 `target_include_directories(...)`（照抄现有的两行）；
3. 加任务：在 CubeMX 里加（推荐），或在 `freertos.c` 的 `USER CODE BEGIN RTOS_THREADS` 里手写 `osThreadNew(...)`。

---

## 4. 每次 Generate Code 之后的 30 秒检查清单

```
git status                 # 看 CubeMX 动了哪些文件
cmake --build build\Debug  # 必须 0 warning 0 error
arm-none-eabi-size build\Debug\New_world.elf   # 看 RAM/FLASH 百分比
arm-none-eabi-nm build\Debug\New_world.elf | Select-String <你的任务名>   # 必须是 T 不是 W
```

---

## 5. 调试输出：为什么用 RTT 而不是 printf

- `printf` 走 newlib 的 `_write` → 半主机/重定向串口，**阻塞**，且在中断里用会死；
- `SEGGER_RTT_printf` 把数据写进目标 RAM 里的环形缓冲区，J-Link/ST-Link + RTT Viewer
  通过调试接口读走，**非阻塞**，格式化缓冲区还是静态的（64 B），所以连
  stack overflow hook 里都能安全打印。

看输出的准备：接上调试器 → 打开 RTT Viewer → 连接时选 *Auto Detection*（它会自动搜索
RAM 里的 `_SEGGER_RTT` 控制块）。

---

## 6. 已经踩过、以后别再踩的坑

| 现象 | 原因 | 处理 |
|---|---|---|
| RTT 一个字符都没有 | 任务函数名大小写不一致 → 被 gc-sections 删掉 | 用第 1 节的 `nm` 自检 |
| 程序跑一下就死了、没输出 | 任务栈溢出但钩子是空的 | 已补 `vApplicationStackOverflowHook` 打印 |
| 创建第 3 个任务就 HardFault | `configTOTAL_HEAP_SIZE` 不够 | 钩子会打印剩余堆，去 FreeRTOSConfig.h 调大 |
| 一调 `HAL_Delay` 整个系统卡住 | it busy-wait，阻塞所有低优先级任务 | 任务里一律用 `osDelay()` |
