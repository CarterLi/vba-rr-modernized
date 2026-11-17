# 视频输出层：VideoSink 与 VideoFrame

> 2026-11-17。记录 `master` 上已有的两层抽象：`src/gba/VideoSink.h`（渲染器接口）与
> `src/common/VideoFrame.h`（一帧画面的描述符）。两个都是重构产物，**不改变任何 1× 输出**：
> 四款 ROM 各 600 帧 `-hashtrace`，重构前后 `ram` / `full` 列 0/602。

## 1. 为什么要多这一层

模拟器原本是「PPU 把第 VCOUNT 行画进 `lineMix`，`CPUDrawPixLine()` 再拷进 `pix`」，
渲染器、存档、AVI、Lua、屏幕文字、`-hashtrace` 全都直接读 `pix`。要再加一个渲染器（比如
内部分辨率更高的那个），只有两条路：改核心（时序/存档全受牵连），或者把「谁来画」与
「画到哪个缓冲区」抽象出来。

选了后者：

- `GBAVideoSink`（`src/gba/VideoSink.h`）——核心只通过它画，不知道对面是软件还是别的。
- `VideoFrame`（`src/common/VideoFrame.h`）——一帧画面自带宽高/步长/位深，消费端不再自己
  从 `theApp.rect` 或 `filterWidth` 反推几何。

软件渲染器 `SoftwareVideoSink` 就在 `src/gba/GBAGfx.cpp:497`，默认实例在 `:635`；
端口切换渲染器时调 `gbaSetVideoSink()`（`:638`，同时刷新 `videoSinkNeedsWrites`）。
核心里的四个调用点：`attachPix`（`V7/GBA.cpp:1533`）、`reset`（`:3115`）、
`drawScanline`（`:3788`）、`frameEnd`（`:3775`）。

## 2. 两条输出，别混

| 输出 | 谁读 | 尺寸 | 契约 |
|---|---|---|---|
| `frame()` | 显示后端（`WinSystem.cpp:307`） | 可以是 N× | 随时可丢，跳帧时不产生 |
| `pix` | 存档、AVI、Lua、OSD、`-hashtrace` | **永 1×** | 布局属于存档格式，不许变 |

`frame()` 是「这一帧该长什么样」，`pix` 是「这一帧的规范形式」。二者内容可以不同（N× 渲染
时更高分辨率），但 `pix` 的字节必须与软件渲染器逐字节一致，否则 `-hashtrace` 的对比就失去
意义。

## 3. 写一个渲染器要守的规则

`src/gba/VideoSink.h` 的文件头注释是权威版本，这里只是索引：

1. **只在模拟线程上调**。渲染器不自己开线程、核心不等线程——否则 `-hashtrace` 漂移。
2. **不持有需要进存档的状态**。读档后核心只调 `reset()`，渲染器从核心内存重画。
3. **`drawScanline()` 可能一次都不来**（跳帧），**`reset()` 可能落在任意 VCOUNT**（读档）。
   所以不能写「必须连续 160 行才自洽」的状态机。
4. **`attachPix()` 给的是全模拟器共用的 1× 缓冲**，布局是存档格式的一部分。
5. **输出不回流**：`frame()` 不能成为下一帧的输入。跨帧累积（时域放大、与上一帧混合）就变成
   了渲染器状态，读档/重放会与录制时不一致。

能力开关 `needsMemoryWrites()` / `needsReplay()` 决定核心要不要替它记录写内存与逐行状态；
不声明就永远收不到 `onMemoryWrite()` / `replayFrame()`。

## 4. VideoFrame 的 `hasBorderPadding`

`pix` 为了 CPU 滤镜的过读，在画面上方留了一行、16/32bpp 时右侧多留一像素。
`data` 永远指向**第一个可见像素**，那块越界余量只在 `hasBorderPadding` 为真时才允许碰。
消费端要么按标志走，要么按 `width`/`height` 老老实实裁——不要假设 `stride` 等于
`width * bpp`。

## 5. 现状

- `master`：只有 `SoftwareVideoSink` 一个实现，输出恒等于重构前的 `pix`。
- `hires` 分支：2× 渲染器（`src/gba/GBAGfxHi.cpp`，复用 `GBAGfxSimd.h` 的向量图元）与
  显示层的 N× 呈现，尚未合入 `master`。合并时这一层的接口（`VideoSink.h`、`VideoFrame.h`）
  是接缝，2× 那侧要按本文件第 2、3 节的契约复核。

## 6. 已知坑

- **`VideoFrame` 是描述符，不是容器**：它不拥有 `data`，别在析构里释放。
- **`frame.bpp` 是 2/3/4**，`systemColorDepth` 是 16/24/32，两者不是一回事。
- 显示后端在 `textMethod != 0` 时会把源换成 `osd`（`pix` 的克隆，为的是让 Lua HUD 不进 AVI），
  那条路径上几何必须继续按 `pix` 算——这正是 `systemPixFrameIn()` 存在的原因。
