# task5 姿态角估计

## 使用子板

- U1P 主控板
- S2 子板：实际为照度 + ICM-20608 六轴 + 温湿度组合板

## 当前实现

程序已实现：

1. 初始化 ICM-20608
2. 读取三轴加速度和三轴角速度
3. 上电后静置约 3 秒，计算 `gx / gy / gz` 平均值作为零偏
4. 标定完成后，把当前静置姿态作为 `pitch / roll` 的显示零点
5. 后续每次角速度都减去零偏
6. `pitch / roll` 使用加速度观测 + 陀螺仪预测的卡尔曼滤波
7. `yaw` 使用 z 轴角速度积分
8. 三个角度都规整到 `[-180, 180)`
9. 串口实时打印角度

## 串口查看

串口参数：

- 波特率：115200
- 数据位：8
- 校验位：None
- 停止位：1
- 流控：None

打开串口后复位板子，会先看到：

```text
task5 ICM-20608 attitude start
ICM addr=...
ICM-20608 found, calibrating... keep still
gyro bias calibrated
attitude zero set, format: pitch roll yaw (deg)
```

之后会持续输出：

```text
pitch= 0.12  roll=-0.08  yaw= 1.34
```

## 使用注意

上电或复位后的 3 秒内一定要让 S2 子板静置，否则零偏和显示零点会被算歪，后续角度会明显漂。

当前坐标约定：

- `pitch` 使用加速度 pitch 观测 + `gy` 融合
- `roll` 使用加速度 roll 观测 + `gx` 融合
- `yaw` 使用 `gz` 积分

如果实物方向和题目定义相反，只需要在 `task5.c` 中对对应轴取负或交换 `gx/gy` 即可。
