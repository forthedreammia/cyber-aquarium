# 赛博鱼缸 · Cyber Aquarium

一颗 30 mm 分光棱镜，一块彩屏，几条像素鱼。ESP32-C3 在 240 × 240 像素上绘制鱼群、水草与水母，屏幕朝上装入斜壳，画面经棱镜反射后可以从桌前观看。

## 怎么玩

| 操作 | 鱼缸的反应 |
| --- | --- |
| 轻敲一次 | 六粒饲料分散落下。鱼错开时间各自追食，吃到后游开。 |
| 快速轻敲两次 | 鱼群受惊散开，稍后恢复巡游。建议两敲相隔 0.1～0.35 秒。 |
| 向左或向右倾斜 | 饲料随倾斜方向漂移，水草弯曲，放平后逐渐回正。 |
| 短按主板 BOOT | 循环切换混养与六种单品种观赏模式，包括小丑鱼、黄倒吊和水母。 |
| 按住 BOOT 约 1 秒再松手 | 循环切换浓密、稀疏和无水草布景。 |
| 按住 BOOT 约 3 秒再松手 | 将画面旋转 180°，适应屏幕装配朝向。 |

开机时按正常桌面姿态静置约 2 秒。若左右倾斜方向相反，放平后按住 BOOT 6 秒再松手，看到 TILT LEFT 时向左倾约 20°，提示消失后放平。方向会保存。

## 硬件与接线

ESP32-C3 Super Mini（4 MB Flash）、1.54 英寸 ST7789 SPI 彩屏（8 针，240 × 240）、JY291 ADXL345 加速度模块和 30 mm 立方分光棱镜。使用 7 根母对母直连线、1 根母对母一分四、1 根母对母一分三。

![整机接线图](docs/wiring.png)

屏幕 SCK、MOSI、CS、DC、RST 依次接 GPIO4、6、7、5、10。传感器 SDA、SCL 分别接 GPIO0、1，CS 接 3V3，SDO 接 GND，I²C 地址为 0x53。背光脚请依具体模块说明接线。

## 烧录

- **从源码编译**：用 Arduino IDE 打开 [CyberAquarium.ino](CyberAquarium/CyberAquarium.ino)。安装 Espressif 的 esp32 开发板包（构建版本 3.3.13）、Adafruit ST7735 and ST7789 Library、Adafruit GFX Library 及其依赖。选择 ESP32C3 Dev Module、4 MB Flash、USB CDC On Boot Enabled，选中主板串口后上传。
- **使用预编译固件**：[下载 4 MB 合并镜像](firmware/cyber-aquarium-c3-4mb.bin)。适用于上述 C3 与接线。使用 esptool 5，将下方 PORT 换为实际串口。此方法写入整片 Flash，会覆盖原固件及已保存的设置。

```sh
esptool --chip esp32c3 --port PORT write-flash 0x0 firmware/cyber-aquarium-c3-4mb.bin
```

## 外壳装配

[下载最终版五件套 3MF](enclosure/compact30-final.3mf)。文件包含一体斜底壳、棱镜前壳、C3 压条和左右屏幕压条。先把屏幕套入前壳定位柱，用两颗 2×5 mm 自攻螺丝锁住两侧压条。C3 的 Type-C 朝向后壁开口、杜邦线朝上，板边落在双托轨上，用两颗 2×8 mm 自攻螺丝固定板尾压条。整理接线，确认 USB 插头可以顺利插入，再用四颗 2×8 mm 自攻螺丝合壳。
