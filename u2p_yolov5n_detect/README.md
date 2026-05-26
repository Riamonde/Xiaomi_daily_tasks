# U2P YOLOv5n COCO 实时检测工程

本工程用于在 U2P 上部署 Ultralytics YOLOv5n（COCO 预训练权重），通过 OpenCV 读取 S4 USB 摄像头，320p 实时推理并绘制检测框，左上角显示 FPS。

## 需要用到的子板

| 功能 | 子板 | 是否必须 | 说明 |
|---|---|---:|---|
| AI 推理与程序运行 | U2P-X3M | 是 | U2P 运行 Ubuntu，X3M 四核 A53，板上有 BPU，但本工程先使用 Ultralytics/PyTorch 路线，默认可跑 CPU。 |
| 视频采集 | S4 摄像头子板 | 是 | S4 是 USB 摄像头子板，摄像头模组 800 万像素，U2P 官方说明中接入后生成 `/dev/video8`。 |
| 实时显示 | E5 触控屏或 HDMI 显示器 | 建议 | E5 本质是 HDMI 显示器 + USB 触控；若只 SSH 运行可用 `--headless`。 |
| 承载/供电 | M1 或主模式 M2 母板 | 是 | 用于给 U2P 和上层子板供电、堆叠连接。 |
| 网络/远程调试 | 以太网或 C1 Wi-Fi | 可选 | 只在安装依赖、下载权重、SSH 调试时需要；U2P 规格书已有以太网能力，C1 不是本任务必需板。 |

不需要 E1/E2/E3/E4/S1/S2/S3/S5/S6/S7/S8。它们分别用于灯、风扇、窗帘、音频、按键/传感器等，与本任务的摄像头目标检测闭环无关。

## 工程结构

```text
u2p_yolov5n_detect/
|-- app.py             # OpenCV 采集、Ultralytics 推理、绘制检测框和 FPS
|-- run.sh             # U2P 启动脚本
|-- requirements.txt   # Python 依赖
`-- README.md
```

## 上传到 U2P

```bash
scp -r u2p_yolov5n_detect root@<U2P_IP>:/root/
```

## 安装依赖

在 U2P 上执行：

```bash
cd /root/u2p_yolov5n_detect
sudo apt-get update
sudo apt-get install -y python3-pip python3-opencv
python3 -m pip install -r requirements.txt
```

如果安装最新版 `ultralytics` 时出现 `polars`、`puccinialin` 相关错误，先清理半安装状态，再按本工程固定版本安装：

```bash
python3 -m pip uninstall -y ultralytics ultralytics-thop polars
python3 -m pip install -r requirements.txt
```

如果 U2P 无法联网，先在其他机器下载适配 U2P Python/aarch64 环境的 wheel 包和 `yolov5n.pt`，再复制到 U2P 离线安装。权重文件建议放到工程目录：

```text
u2p_yolov5n_detect/yolov5n.pt
```

## 运行

默认按 S4 官方 demo 的方式读取摄像头索引 `8`（对应 `/dev/video8`），采集 320x240，推理尺寸 320，并优先使用 U2P HDMI 输出接口显示：

```bash
cd /root/u2p_yolov5n_detect
chmod +x run.sh
./run.sh
```

程序默认使用 `--output auto`，在 U2P 上会优先使用官方 demo 同款 `hobot_vio.libsrcampy.Display()` HDMI 输出，不依赖 `DISPLAY`、X11 或 Qt。

如果明确要使用 OpenCV 桌面窗口，才需要指定桌面显示号：

```bash
DISPLAY=:0 MODEL=./yolov5n.pt ./run.sh --output window
```

如果必须用 `sudo` 才能访问摄像头，同时又要使用 OpenCV 桌面窗口，先尝试保留环境变量：

```bash
sudo -E DISPLAY=:0 MODEL=./yolov5n.pt ./run.sh --output window
```

如果摄像头节点不是 `/dev/video8`：

```bash
SOURCE=0 ./run.sh
```

只通过 SSH 看 FPS，不打开窗口：

```bash
./run.sh --headless
```

## 在本地电脑查看

可以让 U2P 同时启动一个 MJPEG 网页流，本地电脑浏览器访问即可。U2P 和电脑需要在同一网络内。

只在电脑浏览器查看，不输出到 E5：

```bash
sudo MODEL=./yolov5n.pt ./run.sh --output none --stream-port 8091
```

E5 上显示，同时给电脑浏览器查看：

```bash
sudo MODEL=./yolov5n.pt ./run.sh --stream-port 8091
```

然后在本地电脑浏览器打开：

```text
http://<U2P_IP>:8091/
```

如果网络画面仍卡，可以降低网页流宽度或 JPEG 质量：

```bash
sudo MODEL=./yolov5n.pt ./run.sh --output none --stream-port 8091 --stream-width 480 --stream-quality 60
```

指定本地权重：

```bash
MODEL=./yolov5n.pt ./run.sh
```

退出实时窗口：按 `q` 或 `Esc`。

## 摄像头检查

在 U2P 上先确认 S4 是否枚举为视频设备：

```bash
ls /dev/video*
v4l2-ctl --list-devices
```

若没有 `v4l2-ctl`，可先只看 `/dev/video*`。S4 使用说明要求确认生成 `/dev/video8`，并可先运行官方数据通路 demo 验证硬件和 HDMI 输出：

```bash
cd /app/ai_inference/02_usb_camera_sample/
sudo python3 ./usb_camera_fcos.py
```

## 说明

Ultralytics 首次使用 `yolov5n.pt` 时可能尝试联网下载权重。比赛或验收环境建议提前把 `yolov5n.pt` 放进工程目录，避免现场依赖网络。
