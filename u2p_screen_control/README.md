# U2P 屏幕控制工程

本工程用于在 U2P 已连接屏幕的情况下，通过浏览器前端页面控制：

- 风扇：开关、风速百分比
- RGB 灯：开关、颜色、亮度
- 窗帘：开关、开度百分比

工程不依赖第三方 Python 包，使用 Python 标准库启动 HTTP 服务，并通过 Linux `/dev/i2c-*` 直接访问子板。

## 需要使用的子板

| 功能 | 子板 | 说明 |
|---|---|---|
| 风扇 | E2 | PWM 控制风扇开关和风速 |
| RGB 灯 | E1 | RGB 三通道 PWM 控制颜色和亮度 |
| 窗帘 | E3 | 电机窗帘控制开度 |
| 屏幕与运行环境 | U2P + 屏幕 | U2P 上运行网页服务，屏幕打开网页 |

> 需要保证 E1/E2/E3 已正确连接到 U2P 可访问的 I2C 总线上，并且供电正常。

## 工程结构

```text
u2p_screen_control/
├─ app.py                  # 后端服务 + I2C 硬件控制
├─ run.sh                  # 普通启动脚本
├─ start_fullscreen.sh     # 尝试用 Chromium 全屏打开页面
├─ requirements.txt        # 无第三方依赖
└─ web/
   ├─ index.html           # 前端页面
   ├─ style.css            # 页面样式
   └─ app.js               # 前端交互逻辑
```

## 上传到 U2P

在你的电脑上执行，按实际 IP 修改：

```bash
scp -r u2p_screen_control root@<U2P_IP>:/root/
```

如果你是先发到另一台设备，再从那台设备 SSH 到 U2P，也可以把整个 `u2p_screen_control` 文件夹复制过去。

## 在 U2P 上运行

SSH 到 U2P 后：

```bash
cd /root/u2p_screen_control
chmod +x run.sh start_fullscreen.sh
./run.sh
```

服务启动后，在 U2P 屏幕浏览器打开：

```text
http://127.0.0.1:8080
```

如果从同一局域网其他电脑访问：

```text
http://<U2P_IP>:8080
```

## 全屏启动页面

如果 U2P 上安装了 Chromium/Chrome，可以执行：

```bash
./start_fullscreen.sh
```

该脚本会先启动后端服务，然后尝试用 kiosk 全屏模式打开页面。

## I2C 总线选择

程序默认自动扫描 `/dev/i2c-*`。如果自动识别失败，可以指定总线，例如：

```bash
U2P_I2C_BUS=1 ./run.sh
```

或：

```bash
python3 app.py --bus /dev/i2c-1
```

## 权限问题

如果出现 `/dev/i2c-* permission denied`，可以临时用 sudo 运行：

```bash
sudo ./run.sh
```

或者把当前用户加入 i2c 组后重新登录：

```bash
sudo usermod -aG i2c $USER
```

## 纯前端/无硬件测试

如果只想先看页面，不连接子板：

```bash
python3 app.py --simulate
```

此时所有操作只更新页面状态，不会访问硬件。

## 子板地址

程序按照已有实验工程中的地址换算为 Linux 7-bit I2C 地址：

| 子板 | 可能地址 |
|---|---|
| E1 RGB 灯 | `0x60 ~ 0x63` |
| E2 风扇 | `0x64 ~ 0x67` |
| E3 窗帘 | `0x1C ~ 0x1F` |

如果你的硬件地址配置不同，需要修改 `app.py` 中的 `E1_ADDRS`、`E2_ADDRS`、`E3_ADDRS`。
