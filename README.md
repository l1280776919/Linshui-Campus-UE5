# 邻中一日 · 四川省邻水中学老校区

在 Unreal Engine 5.9 里，从启文楼三层教室的后排走到窗边，沿外廊下楼，再穿过球场。按 **T** 把时间调到傍晚，看看雨停后跑道上的倒影。

![邻水中学老校区浮空岛 · UE 实机画面](Docs/Campus.webp)

| 启文楼教室 | 北廊夕照 | 午后暴雨 |
| :---: | :---: | :---: |
| [![教室](Docs/Classroom.webp)](Docs/Classroom.webp) | [![北廊](Docs/North.webp)](Docs/North.webp) | [![暴雨](Docs/Storm.webp)](Docs/Storm.webp) |
| `Open-Classroom.cmd` | `Open-North.cmd` | `Open-Storm.cmd` |

这是一个可编辑的 UE 校园漫游工程。四栋教学楼共建有 **107 间普通教室**，还可以走进格致楼办公室、吴幹楼机房、五四楼阅览室和悯农邨食堂。实验楼保留外观。

建筑位置和室内陈设参考了不同年份的公开影像。房号、座位、部分房间用途和遮挡区域由建模者推定，云海与浮空岛属于艺术设定。项目由个人制作，未经校方核定。图中为公开版实机画面。公开版用 Noto Serif SC 重排了题字石，并把启文楼浮雕改为原创山纹。

## 第一次运行

准备一台支持 **DirectX 12 和 Shader Model 6** 的 Windows 64 位电脑。安装 [Unreal Engine 5.9](https://www.unrealengine.com/download)、[Visual Studio 的「使用 C++ 的游戏开发」工作负载](https://learn.microsoft.com/zh-cn/visualstudio/gamedev/unreal/get-started/vs-tools-unreal-install)及与该引擎匹配的 MSVC 工具链和 Windows SDK。场景使用 Nanite、Lumen 和虚拟阴影贴图。

1. 在 PowerShell 中克隆仓库。工程资产随 Git 下载，无需 Git LFS。

   ```powershell
   git clone https://github.com/l1280776919/Linshui-Campus-UE5.git
   Set-Location .\Linshui-Campus-UE5
   ```

2. 默认引擎目录为 `%ProgramFiles%\Epic Games\UE_5.9`。如装在其他位置，在同一个 PowerShell 窗口设置 `LS_UE_ROOT`，指向**包含 Engine 子目录**的安装目录。例如 `$env:LS_UE_ROOT = 'D:\Epic Games\UE_5.9'`。
3. 运行 `.\Build-Climate.cmd` 编译随项目提供的 CampusClimate 插件。看到 `Build complete` 后，运行 `.\Open-Classroom.cmd` 进入教室，或运行 `.\Edit-Island.cmd` 进入关卡编辑器。

完整工程下载约 2 GB，首次打开需要编译着色器、生成网格和纹理缓存，请留出磁盘空间和加载时间。以后可直接运行根目录的 `Open-*.cmd`。若只想核对启动参数，运行 `.\Open-Classroom.cmd -DryRun`。更换 UE 版本或修改插件源码后，请关闭编辑器再重新编译。

## 去哪里走走

下表列出 20 处起点。在本地项目根目录双击对应文件即可。北廊入口预设为 18:40，东门入口默认从晴天 09:45 开始。

| 区域 | 起点与启动脚本 |
| --- | --- |
| 教学区 | [教室后排](Open-Classroom.cmd) · [启文楼过道](Open-Qiwen.cmd) · [修身楼](Open-Xiushen.cmd) · [格致楼](Open-Gezhi.cmd) · [五四楼](Open-Wusi.cmd) · [北廊花池](Open-North.cmd) |
| 办公与机房 | [格致楼办公室](Open-Office.cmd) · [吴幹楼入口](Open-Wugan.cmd) · [机房](Open-Computer.cmd) |
| 西南院落 | [悯农邨门前](Open-Canteen.cmd) · [食堂内](Open-Dining.cmd) |
| 校门与运动场 | [东门](Open-Island.cmd) · [行政楼前校门](Open-MainGate.cmd) · [南看台](Open-Stand.cmd) · [操场西阶](Open-West.cmd) |
| 路口与东院 | [格致楼前路口](Open-Junction.cmd) · [五四楼前](Open-Yard.cmd) · [东院长阶](Open-Northeast.cmd) · [楼后小路](Open-EastLane.cmd) · [停车场支路](Open-Parking.cmd) |

## 行走、时间与天气

| 操作 | 按键 |
| --- | --- |
| 行走、环顾、加速、跳跃 | **WASD**、鼠标、**Shift**、**空格** |
| 打开漫游设置 | **Esc** 或 **Tab** |
| 打开时间与天气面板 | **T**，拖动时间轴，或用滚轮与方向键微调 |
| 依次切换晴天、阴天、小雨、雨天、暴雨、雨后 | **Y** |
| 开关自动变天 | **U** |
| 暂停或继续时钟、回退或前进半小时 | **P**、`[`、`]` |

默认时钟为 30 倍速，现实 48 分钟走过校园的一昼夜。日照、挂钟、灯光、吊扇和环境声会随时间变化。开启自动变天后，每天 11:00 转阴，13:00 开始下小雨，13:45 雨势加大，14:30 进入暴雨，15:30 回落，16:30 雨停，18:15 放晴。这是预设的初夏天气过程。选定一种天气即可切回手动。

可在启动时指定时间与天气。例如在 PowerShell 中任选一条运行。

```powershell
.\Open-Classroom.cmd -Time 08:20 -Sun -PauseClock
.\Open-Gezhi.cmd -Time 13:20 -AutoWeather -Rate 120
.\Open-Stand.cmd -AfterRain -Time 17:40 -Fast
```

`-Time` 采用 24 小时制。`-Rate` 可选 0、1、30、120、600。固定天气可选 `-Sun`、`-Cloud`、`-Drizzle`、`-Rain`、`-Storm`、`-AfterRain`。添加 `-Fast` 可降低渲染负载，`-Silent` 可单次静音。

## 修改工程

从 [Campus.uproject](Campus/Campus.uproject) 打开项目。主关卡为 `/Game/Maps/Island`。[Walk](Campus/Content/Walk) 保存漫游蓝图和界面，[CampusClimate](Campus/Plugins/CampusClimate/Source/CampusClimate) 提供时间、天气及环境联动逻辑，[Climate/Data](Campus/Content/Climate/Data) 保存运行时数据。移动建筑或改变屋顶轮廓时，也要检查遮雨范围与室内外判定。

## 许可与署名

项目源码采用 [MIT](LICENSE)。原创模型、场景与渲染图采用 [CC BY 4.0](ASSETS.md)，请署名 **l1280776919**。第三方资产和引擎各有许可，复用前请查看[第三方声明](THIRD_PARTY.md)和[素材清单](Licenses/sources.json)。

远景地形使用 Copernicus DEM。下列署名适用于相应的衍生成果。

> produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.
>
> The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM-30.
