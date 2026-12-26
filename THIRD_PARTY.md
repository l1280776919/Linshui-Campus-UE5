# 第三方素材与制作说明

[逐项来源清单](Licenses/sources.json)列出模型、纹理、天空、地形、字体与图标的原始页面。清单中的文件摘要对应来源文件。导入 UE 时部分素材经过裁剪、贴图通道转换、网格重建、实例化或图集排版，生成的 `.uasset` 会有不同的文件摘要。

## 远山与高程

远景取自 [Copernicus DEM GLO-30 Public，2021 版](https://registry.opendata.aws/copernicus-dem/)的两幅地表高程图。项目采样了距校区约 1.24 至 20.8 千米的山地，经插值、坐标转换和局部艺术调整后，生成 16 个 `LS_Hills_` 网格。仓库包含衍生网格，原始栅格可由来源清单中的公开链接获取。

请遵循 [Copernicus DEM 数据许可](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM)并保留以下衍生成果署名。数据集 DOI 为 [10.5270/ESA-c5d3d65](https://doi.org/10.5270/ESA-c5d3d65)。

> produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.
>
> The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM-30.

转发或公开地形及其衍生成果时，请保留以上署名和免责声明，并向后续使用者传递同等义务。请勿暗示数据提供方、许可方或 Copernicus 相关机构为本项目背书。详见[数据许可第 22–24 页](https://dataspace.copernicus.eu/sites/default/files/media/files/2025-06/copernicus_contributing_mission_data_access_v2_cop_dem_licenses.pdf#page=22)。

## 模型、地表与天空

下列指定素材采用 [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)。感谢原作者和素材平台。项目作者的其他原创贡献按 [ASSETS.md](ASSETS.md) 授权。

| 来源 | 在场景中的用途 |
| --- | --- |
| [Poly Haven](https://polyhaven.com/license) | 乔木、灌木、草地、苔石、教室与食堂物件、岩壁，以及道路、墙面、地板、木材、织物和运动场等 PBR 材质。Coastal Cliff 01 仅供地层起伏采样。 |
| [Poly Haven HDRI](https://polyhaven.com/hdris) | Kloofendal 两组天空、Qwantani Dusk 2 和 Jenelle van Heerden 的 [Seal Point Rocks](https://polyhaven.com/a/seal_point_rocks)。后者取地平线以上的天空。 |
| [ambientCG](https://docs.ambientcg.com/license/) | [Terrazzo001](https://ambientcg.com/a/Terrazzo001) 水磨石、[Metal009](https://ambientcg.com/a/Metal009) 钢材及 [Metal027](https://ambientcg.com/a/Metal027) 看台涂装。 |
| [BlenderKit · Ahorn tree](https://www.blenderkit.com/api/v1/assets/608b63e1-a9c0-411a-b2ef-530c68016529/) | Blendkit Community 制作的槭树。项目对树根、枝叶和树冠做了适配。CC0 仅指该版本资产，其他 BlenderKit 资源需单独核对。 |

## 字体与图标

界面使用预先绘制的图集，运行时无需安装字体。Noto Serif SC Bold 字体文件另载 (c) 2017-2024 Adobe (http://www.adobe.com/). 公开版题字石采用 Noto Serif SC 重新排版，启文楼浮雕采用项目原创的山纹。

| 来源 | 用途 | 随附许可 |
| --- | --- | --- |
| [Noto Serif SC Bold](https://fonts.google.com/specimen/Noto+Serif+SC) | 标题与题字 | [SIL OFL 1.1](Licenses/NotoSerifSC-OFL.txt) |
| [Noto Sans SC](https://fonts.google.com/specimen/Noto+Sans+SC) | 中文菜单与提示 | [SIL OFL 1.1](Licenses/NotoSansSC-OFL.txt) |
| [Barlow Condensed SemiBold](https://fonts.google.com/specimen/Barlow+Condensed) | 数值与按键 | [SIL OFL 1.1](Licenses/BarlowCondensed-OFL.txt) |
| [Phosphor Icons 2.1.2](https://www.npmjs.com/package/@phosphor-icons/web/v/2.1.2) | 操作与方向图标，Copyright (c) 2020-2021 Phosphor Icons | [MIT](Licenses/Phosphor-LICENSE.txt) |

## 场景美术与环境声

食堂灯箱的十二道菜品由 ImageGen 生成，仅用于场景示意。板书、书刊和笔记等通过程序绘制。风吹树叶与鸟鸣、篮球落地、电铃、院落雨声和吊扇声由 Sound 生成并经过剪辑、响度调整等处理。工程未使用学校现场录音。

## 建模参考

教学空间参考[启文楼三层活动报道](https://www.scjyxw.com/szjy/guangan/20250824/1000010000424416.html)、[底楼讲座](https://gas.newssc.org/system/20251028/003601336.html)、[南信大母校行视频](https://www.bilibili.com/video/BV1r3411d73Z/?t=16.7)及[校友回访视频](https://www.bilibili.com/video/BV1UN411R7Qz/?t=14.5)。西南院落参考[悯农邨北入口](https://www.sohu.com/a/671181942_483111)及[食堂大厅与后厨报道](https://local.newssc.org/system/20221024/003355078.htm)。这些外部作品仅供核对空间和物件，权利归各自作者或发布方。

## 引擎与制作工具

使用者需另行安装 [Unreal Engine](https://www.unrealengine.com/download) 及引擎随附的插件，包括 ArchVisCharacter 和 ProceduralMeshComponent。使用或发布打包成果前，请查阅 [Epic 的引擎许可协议](https://www.unrealengine.com/eula/unreal)。植被离线处理使用了 Arseny Kapoulkine 的 [meshoptimizer](https://github.com/zeux/meshoptimizer)（MIT）。该工具无需随项目安装。
