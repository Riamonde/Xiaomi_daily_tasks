# task3 智能温湿度计工程说明

## 1. 硬件连接

- U1P 主控板
- S1：按键板
- S2：温湿度传感器板
- E1：四位数码管 + RGB LED 板

> 注意：压缩包里的温湿度 demo 实际在 `S8-DEMO`，驱动函数为 `s8_read_sht3x()`；本工程已经把这部分重命名为 `s2_th.c / s2_th.h`，便于对应你的任务描述中的 S2 温湿度传感器。

## 2. 实现功能

### 正常温湿度计模式

- 短按 SW1：打开温湿度计。
- 打开后每秒读取一次温湿度。
- E1 四位数码管显示：左两位温度，右两位湿度。
- 温度和湿度都四舍五入到个位。
- 例：温度 27.3，湿度 42.7，显示 `2743`。
- 再次短按 SW1：关闭温湿度计，数码管清空。

### 历史记录模式

- 长按 SW1：进入历史记录模式，E1 LED 亮起。
- 最近 100 条温湿度数据通过循环队列保存。
- SW2：前进到更新的一条记录。
- SW3：后退到更早的一条记录。
- 再次长按 SW1：退出历史记录模式，E1 LED 熄灭，回到正常显示。

## 3. 代码位置

主程序：

```text
task3/demo/Project/Application/src/task3.c
```

温湿度传感器驱动：

```text
task3/demo/Project/GD32F470Z_BSP/src/s2_th.c
task3/demo/Project/GD32F470Z_BSP/inc/s2_th.h
```

按键驱动：

```text
task3/demo/Project/GD32F470Z_BSP/src/s1.c
task3/demo/Project/GD32F470Z_BSP/inc/s1.h
```

E1 数码管和 LED 驱动：

```text
task3/demo/Project/GD32F470Z_BSP/src/e1.c
task3/demo/Project/GD32F470Z_BSP/inc/e1.h
```

## 4. 编译和烧录

进入目录：

```bash
cd task3/demo/Project/CMAKE_Project
```

Windows：

```bat
build_and_flash.bat
```

Linux：

```bash
bash build_and_flash.sh
```

烧录文件：

```text
build/TASK3.hex
```

## 5. 测试顺序建议

1. 先烧录 S1-DEMO，确认 SW1、SW2、SW3 的键值是否分别为 1、2、3。
2. 再烧录温湿度 demo，确认传感器能通过串口输出温湿度。
3. 再烧录本 task3 工程。
4. 短按 SW1，数码管应显示温湿度，例如 `2743`。
5. 等待几秒积累历史记录。
6. 长按 SW1，LED 应亮起，进入历史模式。
7. 按 SW3 查看更早记录，按 SW2 查看更新记录。
8. 再次长按 SW1，LED 熄灭，返回正常显示。

## 6. 现场常见问题

### 6.1 数码管不亮

检查 E1 是否插在正确位置；如果 E1-DEMO 也不亮，说明硬件连接或供电有问题。

### 6.2 温湿度一直显示 0000

优先检查传感器是不是课程所说的 S2 温湿度板。如果你烧录原始 `S8-DEMO` 能读出温湿度，而本工程不能，说明传感器地址可能需要改。可在 `s2_th.h` 中修改：

```c
#define TH_ADDRESS_S2 0x88
```

### 6.3 按键不灵敏

本工程用 20ms 扫描按键，长按阈值是 1200ms。可以在 `task3.c` 顶部调整：

```c
#define LONG_PRESS_MS 1200u
#define KEY_SCAN_INTERVAL_MS 20u
```
