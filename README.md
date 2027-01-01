# 棱镜悬浮鱼缸 Prism Aquarium

<p align="center"><img src="docs/preview.gif" width="360" alt="鱼缸画面"></p>

一块 ESP32-C3、一块 1.54 寸小屏和一颗 25 mm 分光棱镜，就是一个鱼悬浮在玻璃方块里的桌面鱼缸。敲一下桌子会撒鱼食，倾斜它水会流动，按一下会涌出一大片气泡。

*A palm-sized floating aquarium: ESP32-C3 + 1.54" ST7789 + 25.4 mm beam-splitter cube. Knock to feed, tilt for a current, press for a rush of bubbles. Firmware and a PC preview are both here; the docs are in Chinese, and the serial command `HELP` answers in English.*

## 功能

- 16 条鱼，每次开机随机搭配；另有海天使、虾、蟹、海葵、珊瑚和水草
- 海马、章鱼、水母不定时来访，还有大约一小时才出现一次的金色的鱼
- 敲一下喂食，快速敲两下惊吓鱼群
- 倾斜鱼缸会产生水流，鱼、气泡、水草都跟着漂
- 按键：短按气泡爆发，长按召唤访客
- 满缸时约 25 帧/秒
- 用现成模块和面包板就能搭，不用打板

| 气泡爆发和访客 | 倾斜水流 |
|---|---|
| ![气泡爆发](docs/button.gif) | ![倾斜水流](docs/tilt.gif) |

以上画面由[电脑预览](#电脑预览)生成，用的是固件自己的模拟和渲染代码。

## 快速开始

1. 按[采购清单](#采购清单)备料，按[接线](#接线)连好。
2. 用 Chrome 或 Edge 打开 <https://espressif.github.io/esptool-js/>，把 [`release/merged.bin`](release/merged.bin) 写到地址 `0x0`。
3. 屏幕平放，把棱镜压在显示区正中，从侧面平视。

## 采购清单

| 件 | 规格 | 数量 | 下单前确认 |
|---|---|---|---|
| 主控 | ESP32-C3 SuperMini，4 MB Flash | 1 | 想免焊就买已焊排针的 |
| 屏幕 | 1.54 寸 IPS，ST7789，240×240，SPI，**8 针带 CS** | 1 | 7 针无 CS 的版本不适用 |
| 棱镜 | 25.4 mm 立方体**分光棱镜**，50/50 镀膜 | 1 | 普通玻璃方块或无镀膜的会很暗 |
| 敲击和倾斜传感器 | ADXL345 或 ADXL346 模块（GY-291），I²C | 1 | 可选；不装就没有敲击和倾斜水流，喂食只能用串口 `FEED`，按键功能不受影响 |
| 面包板 | 400 孔 | 1 | 3V3 要接 4 处、GND 要接 3 处，用面包板的电源轨分出来 |
| 杜邦线 | 公对母、公对公，10 cm | 各 20 根 | 屏幕信号速度快，线尽量短 |
| 数据线 | USB-C，**能传数据** | 1 | 只能充电的线无法烧录 |

## 接线

先拔掉 USB。

| ESP32-C3 | 屏幕 | ADXL345 / 346 |
|---|---|---|
| 3V3 | VCC、RST/RES | VCC、CS |
| GND | GND | GND、SDO |
| GPIO6 | SCL/SCK | |
| GPIO7 | SDA/MOSI | |
| GPIO4 | DC | |
| GPIO5 | CS | |
| GPIO10 | BLK/BL | |
| GPIO0 | | SDA |
| GPIO1 | | SCL |

- 按模块丝印接，不要按针脚顺序接；不同批次的顺序可能不同。
- 屏幕上的 SCL/SDA 是 SPI 信号，传感器上的 SCL/SDA 是 I²C，**两组不能并在一起**。
- BL 接 GPIO10 可以调亮度。模块上要有背光三极管（常见 8 针款都有）；不确定就在中间串一个 100 Ω 电阻。
- 按键用 SuperMini 自带的 BOOT 键（GPIO9），不用另外接。

## 烧录

**网页烧录**：见[快速开始](#快速开始)。

**命令行**：

```bash
esptool.py --chip esp32c3 write_flash 0x0 release/merged.bin
```

**自己编译**：装好 [PlatformIO](https://platformio.org/) 后，在仓库根目录运行

```bash
pio run -e esp32c3 -t upload
```

- 连不上时：按住 BOOT，插上 USB，再松开。
- 用 `merged.bin` 重新烧录会清掉保存的鱼种、灵敏度、亮度、倾斜方向和画面方向，恢复默认。

## 安装棱镜

1. 屏幕平放，发光面朝上；棱镜压在显示区正中（显示区中心距排针那一侧的板边约 20.3 mm，不是模块的中心）。
2. 从侧面平视棱镜，转动棱镜，直到看见屏幕的倒影。
3. 棱镜外露出的屏幕边缘用黑卡纸或外壳挡住。固件已把最外 10 像素涂黑。
4. 默认的画面方向是：排针（USB）一侧朝后，人从对面看。如果鱼是倒的，或你要从别的方向看，用串口命令 `ROT 0`~`ROT 7` 逐个试，会自动重启并记住。

## 操作

| 操作 | 效果 |
|---|---|
| 敲一下 | 撒 6 粒鱼食，鱼来追食 |
| 快速敲两下 | 鱼群受惊，各自加速游开 |
| 左右倾斜鱼缸 | 水往低的一侧流；放平后回荡一下再停 |
| 短按 BOOT | 气泡爆发：缸底涌出一大片气泡，水草跟着摇晃，约 2 秒 |
| 长按 BOOT 约 1 秒 | 召唤下一位访客：海马 → 章鱼 → 水母 → 金色的鱼，轮流来；缸里已有的访客会先离开 |

按住 BOOT 再上电会进入下载模式，不会启动鱼缸，这是正常的。

### 串口命令

波特率 115200，用任意串口工具，或 `pio device monitor`。

| 命令 | 效果 |
|---|---|
| `HELP` | 列出全部命令和鱼种代码 |
| `FEED` / `SCARE` | 同敲一下 / 快速敲两下，没装传感器也能用 |
| `BUB` / `CALL` | 同短按 / 长按 BOOT |
| `VIS SEA` / `OCT` / `JEL` / `GLD` | 马上叫来海马 / 章鱼 / 水母 / 金色的鱼；`VIS OFF` 让它离开 |
| `SET 1 GPY` | 指定第 1 组的鱼种，重启后生效；`SHOW` 查看，`RESET` 恢复随机 |
| `TAP 32` | 敲击阈值 8~255，越小越灵敏，会保存 |
| `FLOW 100` | 不用传感器试水流，持续 6 秒；-100 向左，100 向右 |
| `TILT RIGHT` | 教它哪边是右，会保存，见下文 |
| `TILT ZERO` | 把现在的姿势当作水平 |
| `BRI 60` | 背光亮度 1~100，默认 100，会保存 |
| `ROT 4` | 画面方向 0~7，默认 4（经棱镜反射后是正的），会保存 |

### 倾斜水流

- 超过约 2 度开始有水流，约 20 度达到最强。前后倾斜不起作用。
- 每次上电时的姿势当作水平，所以**上电时要放平**。放着不动 20 秒后，会把当时的姿势重新当作水平。
- 第一次使用，或水流方向不对时：先放平等几秒，再把鱼缸**右侧压低 10 度以上并保持住**，发送 `TILT RIGHT`。

### 自己会发生的事

- **开机**：先是空缸，约 10 秒内鱼从两边一条条游进来。
- **吐泡泡**：停着不动的鱼偶尔吐一个泡泡，有时两个。
- **浮游光点**：水里有十来个微光慢慢亮起、飘一会儿、再熄灭。
- **金色的鱼**：平均一小时左右来一次，待一分钟左右。想改频率，改 `firmware/sim.cpp` 里的 `GUEST_ODDS`（每 5 分钟抽一次，0.09 就是 9%）。

## 常见问题

| 现象 | 处理 |
|---|---|
| 黑屏 | 先查 BLK 有没有接好，再查 USB 线是不是只能充电 |
| 画面偏移、边上有残影 | 部分面板有 80 行偏移：改 `firmware/lgfx_setup.h` 里的 `cfg.offset_y`，试 0 或 80 |
| 红蓝颜色对调 | 改 `firmware/lgfx_setup.h` 里的 `cfg.rgb_order` |
| 鱼是倒的 | 串口发 `ROT 0`~`ROT 7` 逐个试 |
| 敲击没反应 | 看上电时串口有没有 `knock sensor: ADXL345` 或 `ADXL346`；有就用 `TAP` 调低阈值，没有就查接线 |
| 画面每隔一阵停顿约 1 秒 | 传感器断线后会定期重试，接好后自动恢复 |

## 电脑预览

`preview/` 用固件自己的代码在电脑上生成画面，不需要开发板。需要 C++ 编译器，以及带 numpy 和 Pillow 的 Python：

```bash
c++ -O2 -w -Ipreview/stub preview/main.cpp $(ls firmware/*.cpp | grep -v tap.cpp) -o aquarium-preview
./aquarium-preview 3 frames.raw
python preview/to_gif.py frames.raw preview.gif frames.png
```

第一个参数是随机种子，换一个数就换一缸鱼。其他模式（倾斜、按键、统计）见 [`preview/main.cpp`](preview/main.cpp) 开头。

## 目录

| 位置 | 内容 |
|---|---|
| `firmware/` | 固件源码（Arduino 框架，PlatformIO 编译） |
| `release/` | 可直接烧录的固件 |
| `preview/` | 电脑预览程序 |
| `tools/` | 生成部分动物图案的脚本（来自上游） |
| `docs/` | 图片和上游原说明 |

## 来源与许可

MIT 许可，见 [LICENSE](LICENSE)。本项目建立在这些作品之上：

- [mochimochi-man/Aquarium_Espresso_C3](https://github.com/mochimochi-man/Aquarium_Espresso_C3)（MIT）：最初的鱼缸程序，鱼的模拟、渲染和鱼图
- [baggioyfan/cyber-aquarium-c3](https://github.com/baggioyfan/cyber-aquarium-c3)（MIT，基于提交 `5a41213`）：棱镜版画面、海天使、小丑鱼等手绘动物和缸底造景，原说明见 [docs/UPSTREAM_README.md](docs/UPSTREAM_README.md)
- [mochimochi-man/Aquarium_Clione_ESP32](https://github.com/mochimochi-man/Aquarium_Clione_ESP32)（MIT）：海天使素材
- [LovyanGFX](https://github.com/lovyan03/LovyanGFX)：屏幕驱动，编译时自动下载

据最初作者说明，原项目附带的图片由 Grok 和 Gemini 生成。

本项目新增：喂食与追食、敲击识别、倾斜水流、受惊逃散、气泡爆发、召唤访客、开机游入、吐泡泡、浮游光点、金色的鱼、串口调节、帧率优化和电脑预览。
