# 赛博鱼缸 · Cyber Aquarium

用 ESP32-C3 Super Mini（4 MB Flash）驱动 8 针 SPI 彩屏，透过立方分光棱镜看像素鱼群和水母。装上 JY291 ADXL345 后，可以轻敲喂食、双敲惊鱼，也可以倾斜鱼缸改变水流。

## 先按屏幕选版本

| 棱镜 | ST7789 屏幕 | 固件和源码 | 接线 | 3D 打印 |
| --- | --- | --- | --- | --- |
| 30 mm | 1.54 英寸，240 × 240 | [BIN](firmware/cyber-aquarium-c3-4mb.bin) · [Arduino](CyberAquarium/CyberAquarium.ino) | [接线图](docs/wiring.png) | [五件套](enclosure/compact30-final.3mf) |
| 50 mm | 2.8 英寸，240 × 320 | [BIN](firmware/cyber-aquarium-50mm-c3-4mb.bin) · [Arduino](CyberAquarium50/CyberAquarium50.ino) | [接线图](docs/wiring50.svg) | [三件套](enclosure/compact50-final.3mf) |

打开文件后点 Download raw file 下载。50 mm 版的动画居中显示，上下各留 40 像素黑边。

**只接 C3 和 1.54 英寸屏幕拍照**可下载 [30 mm 展示包](photo30.zip)，含固件、源码和接线说明。每次启动默认混养和浓密水草，支持 BOOT 切换，敲击和倾斜功能需要正式版及传感器。

## 接线

拔掉 USB，按模块丝印接线。两版信号线共用下面的分配，使用 7 根一对一母对母杜邦线。

| C3 | TFT | ADXL345 |
| --- | --- | --- |
| GPIO4 | SCL / SCK | — |
| GPIO6 | SDA / DIN / MOSI | — |
| GPIO10 | RST / RES | — |
| GPIO5 | DC | — |
| GPIO7 | CS | — |
| GPIO0 | — | SDA |
| GPIO1 | — | SCL |

- 一分四的单头接 C3 的 3V3（3.3），分头接 TFT VCC、ADXL345 VCC、ADXL345 CS，第四头留给需要接 3.3 V 的背光。
- 一分三的单头接 C3 的 GND（G），分头接 TFT GND、ADXL345 GND、ADXL345 SDO/ALT。传感器地址为 0x53，INT1 和 INT2 留空。
- 30 mm 样机需要接 BL 才亮，50 mm 样机 BLK 悬空即可亮。只有确认模块允许背光直接接 3.3 V 时，才接第四个分头。其余空头单独绝缘。

## 烧录

合并镜像从 0x0 写入，会覆盖原固件和已保存的设置。在项目根目录使用 esptool 5，把 PORT 换成实际串口，按尺寸只运行对应的一行。

```sh
# 30 mm
esptool --chip esp32c3 --port PORT write-flash 0x0 firmware/cyber-aquarium-c3-4mb.bin
# 50 mm
esptool --chip esp32c3 --port PORT write-flash 0x0 firmware/cyber-aquarium-50mm-c3-4mb.bin
```

自行编译时用 Arduino IDE 打开对应的 ino。选择 ESP32C3 Dev Module、4 MB Flash、USB CDC On Boot Enabled。构建使用 Arduino-ESP32 3.3.13、Adafruit ST7735 and ST7789 Library、Adafruit GFX Library 和 Adafruit BusIO。

## 打印与装配

两版均采用倾斜一体上壳、USB U 形槽底板和 T 形 C3 中压条，30 mm 版另有两根屏幕压条。打印前核对屏幕 PCB 和四孔中心距。30 mm 对应 32 × 43.7 mm、孔距 27 × 38.7 mm，50 mm 对应 51 × 81.2 mm、孔距 45 × 75.2 mm。

1. 从上壳内侧放入屏幕。30 mm 版两侧压条各用 1 颗 M2×5 自攻螺丝，50 mm 版四角各用 1 颗 M2×5。
2. 将 C3 放进底板，按键朝底部两个小孔，杜邦线朝上，Type-C 对准 U 形槽。T 形压条的长舌从两排插头之间伸向 USB，横边对准两个定位柱，用 2 颗 M2×8 自攻螺丝固定。新压条已做几何检查，实物配合待验证，先试插数据线并确认主板稳固。
3. 用薄双面胶将 ADXL345 固定在底板内侧支架上，确认敲击能传到模块。整理线束，底板对准上壳，从底面四角拧入 4 颗 M2×8 自攻螺丝。最后放上棱镜。
4. 每台备 M2×8 共 6 颗。另备 M2×5，30 mm 用 2 颗，50 mm 用 4 颗。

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
