# U2P 语音关键词检测与录音

本工程用于在 U2P + S3 麦克风子板上实现后端录音控制台：

```text
前端点击启用监听 -> U2P 后端循环 tinycap 录短片段 -> ASR 判断“你好小爱”
-> 命中后显示“成功检测到关键词，正在录音” -> tinycap 录音 5 秒
-> 页面播放或 E4 扬声器 tinyplay 播放
```

当前已把浏览器麦克风依赖移除。前端只是控制台；S3 录音和 E4 播放都在 U2P 后端执行。

## 需要用到的子板

| 功能 | 子板 | 说明 |
|---|---|---|
| 主控与网页服务 | U2P-X3M | 运行 HTTP 服务、tinycap/tinyplay、后续 ASR/大模型调用 |
| 麦克风输入 | S3 | 官方录音命令：`tinycap ... -D 0 -d 0 -t 5 -b 16 -r 16000` |
| 播放回放 | E4 或系统扬声器 | 官方播放命令：`tinyplay -D 0 -d 1 -r 16000 <wav>` |
| 显示/控制 | E5、HDMI 屏或电脑浏览器 | 只作为前端控制台，不采集本机麦克风 |
| 承载/供电 | M1 或主模式 M2 | 给 U2P/S3/E4/E5 供电和堆叠 |

## 运行

安装腾讯云 ASR SDK：

```bash
python3 -m pip install -r requirements.txt
```

配置腾讯云密钥。不要写进代码，也不要提交到仓库：

```bash
export TENCENTCLOUD_SECRET_ID="你的SecretId"
export TENCENTCLOUD_SECRET_KEY="你的SecretKey"
export TENCENT_ASR_REGION="ap-beijing"
```

`TENCENT_ASR_REGION` 默认是 `ap-guangzhou`，通常不用改。

```bash
cd /home/sunrise/u2p_keyword_recorder
chmod +x run.sh
./run.sh
```

浏览器打开：

```text
http://127.0.0.1:8092/
```

如果没接 E5，也可以在电脑浏览器打开：

```text
http://<U2P_IP>:8092/
```

此时电脑浏览器不会申请电脑麦克风，只是远程控制 U2P 后端。

## 当前功能

- `启用监听`：调用 `/api/listen/start`，后端后台线程循环执行 2 秒 `tinycap` 片段。
- `停止`：调用 `/api/listen/stop`，停止后端监听线程。
- `手动触发录音`：调用 `/api/record`，直接用 S3 录 5 秒。
- `调试唤醒`：调用 `/api/debug/wake`，在未接 ASR 时模拟检测到“你好小爱”。
- `页面播放`：浏览器播放后端保存的 `recordings/latest.wav`。
- `扬声器播放`：调用 `/api/play`，后端执行 `tinyplay -D 0 -d 1 -r 16000 recordings/latest.wav`。

## 腾讯云 ASR

后端使用腾讯云 `SentenceRecognition` 做短音频识别。每轮监听会：

```text
tinycap 录 2 秒 wake chunk -> SentenceRecognition -> 文本包含“你好小爱” -> 触发正式录音
```

如果没有配置 `TENCENTCLOUD_SECRET_ID` / `TENCENTCLOUD_SECRET_KEY`，`asr_transcribe()` 会返回空文本，不会自动唤醒；仍可用页面上的“调试唤醒”验证 S3/E4 录放链路。

当前只实现“你好小爱”唤醒录音；结构化点单未实现。后续语音点餐可以复用同一个录音链路：

```text
recordings/latest.wav -> ASR 转文字 -> 大模型解析为结构化订单 JSON
```

## 官方命令验证

先在 U2P 上确认 S3/E4 链路：

```bash
tinycap /userdata/test.wav -D 0 -d 0 -t 5 -b 16 -r 16000
tinyplay -D 0 -d 1 -r 16000 /userdata/test.wav
```

## 扩展功能状态

- 静音检测：当前版本暂未启用。后端 tinycap 是固定时长录音，若要“停说 1 秒自动停止”，建议后续改成 ALSA 流式采集或分段 VAD。
- 降噪：需要底层多通道原始音频或 ASR 前处理；当前只使用官方 tinycap 单路 WAV。
- 声学回声消除：当前录音和播放分阶段执行，录音完成后才 tinyplay 回放。若后续要边播放边录音，需要系统级 AEC 或多通道回声消除算法。
