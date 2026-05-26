task3 智能温湿度计

主程序：demo/Project/Application/src/task3.c
编译烧录：demo/Project/CMAKE_Project/build_and_flash.bat 或 build_and_flash.sh

功能：
1. 短按 SW1 打开/关闭温湿度计。
2. 打开后 E1 四位数码管每秒显示一次温湿度：左两位温度，右两位湿度，均四舍五入到个位。
3. 长按 SW1 进入/退出历史记录模式；历史模式下 E1 LED 亮起。
4. 历史模式下 SW2 查看更新记录，SW3 查看更早记录，最多保存最近 100 条。

注意：压缩包里的温湿度 demo 在 S8-DEMO，本工程已经把其 SHT3x 驱动重命名为 s2_th.c/h，对应任务中的 S2 温湿度传感器。
