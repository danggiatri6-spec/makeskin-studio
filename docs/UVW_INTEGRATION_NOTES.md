# MakeSkin Studio：UVW 骨骼后端与头身双贴图集成说明

> **分支**：`feature/uvw-rig-two-part-skin`（基于 `main` `35bd1d0`）
> **日期**：2026-12-03

---

## 1. 模块与 CMake 依赖关系

- 完整保留 `main` 原有 Qt6 桌面端（`FaceMorphDock`、`UVEditor`、`UVGuideGenerator`、`TextureLayoutProfile`、`Preview3D`、`AssetLibraryDock`、`MtlDocument`、`AvatarMaterialProfile`、5 国语言翻译资源、MakeHuman 资产安装规则与全部 10 个原有测试）。
- 新增 **纯 C++17** 静态库 `makeskin_uv_core`（`src/uv/TwoPartSkinRemapper.{hpp,cpp}`）与测试 `TwoPartSkinRemapperTests`，零外部依赖。
- 新增 **可选** 静态库 `makeskin_rig_core`（`src/rig/IRigSession.hpp`、`src/rig/UvwRigBackend.{hpp,cpp}`）与测试 `UvwRigBackendTests`：
  - 通过 `MAKESKIN_UVW_SOURCE_DIR`（默认 `../UVW/source`）检测是否存在 `avatar_runtime/CMakeLists.txt`；
  - 若存在则设置 `MAKESKIN_HAS_UVW=TRUE`，禁用 UVW 内部测试目标后以 `EXCLUDE_FROM_ALL` 链接 `uvw::avatar_runtime`（由 CMake 自动对链接目标传播 `cxx_std_20`，全项目基线仍保持 C++17）；
  - 若不存在（如独立 GitHub Actions CI 环境），明确打印禁用状态并跳过 `makeskin_rig_core` 与 `UvwRigBackendTests`，不影响原有桌面端与 `makeskin_uv_core` 构建。

---

## 2. 当前实现边界与未完成项

1. **导入/求值骨骼数据 ≠ `Preview3D` 已实现 GPU 顶点蒙皮**：
   - `UvwRigBackend` 已真实连接 `uvw::avatar_runtime`（`AvatarInstance`、`AnimationPlayer`、`FacialAnimator`），可输出 `skinMatrices()` 与 `DebugBoneSegment`；
   - **但 `Preview3D`（OpenGL 3.3 视口）尚未接入 `IRigSession`**，当前尚未在 GPU Vertex Shader 中执行蒙皮变形或绘制骨骼调试线。
2. **UI 接线尚待后续迭代**：`TwoPartSkinRemapper` 尚未接入 `MainWindow` 导出菜单；`UvwRigBackend` 尚未接入 `MainWindow` 动作播放控件。

---

## 3. 本机验证与依赖限制

- **CMake 配置**：在 `K:\makeskin-studio-github-work` 执行 `cmake` 时，成功检测到 `UVW runtime enabled from: K:/makeskin-studio-github-work/../UVW/source`，随后在 `find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets LinguistTools)` 处终止，原因是**本机未安装 Qt 6.5+（缺失 `Qt6Config.cmake`）**。
- **Qt6 桌面端与 10 个 Qt6 测试**：因本机缺少 Qt6 SDK，需推送到 GitHub 后由 GitHub Actions Windows CI（`Qt 6.8.3 + MSVC 2022`）完成编译与运行验证。
- **独立模块编译与测试（本机 Clang 23.1.6，`-Wall -Wextra`）**：
  - `TwoPartSkinRemapperTests`（纯 **C++17**）：编译通过，运行输出 `TwoPartSkinRemapperTests passed.`
  - `UvwRigBackendTests`（**C++20**，链接 `uvw_avatar_runtime` / `uvw_avatar_asset` / `uvw_avatar_core`）：编译通过，运行输出 `UvwRigBackendTests passed.`


---

## 补充：身体模型（OBJ / GLB）与 `.skin` 导出模块（`feature/export-body-obj-glb-and-skin`）
- 新增纯 C++17 静态库 `makeskin_export_core`（无 Qt / 无外部库依赖）：
  - `BodyModelExporter::exportObj()`：导出 Wavefront `.obj` + 配套 `.mtl`，保留 `HeadSkin` / `BodySkin` 多材质分组。
  - `BodyModelExporter::exportGlb()`：导出标准 glTF 2.0 二进制 `.glb`（含 `POSITION` + `min/max`、`NORMAL`、`TEXCOORD_0`、`indices` 与材质槽）。
  - `SkinPackageExporter::exportSkinBundleDirectory()` / `exportSkinArchive()`：内置零依赖 PNG 编码与 Store ZIP 打包，直接导出 `skin.json`（`uvw-skin-override-v1`）+ `skin_head_2048.png` + `skin_body_2048.png` 为 `.skin/` 目录或单文件 `.skin` 包。
- `ExportBodyObjGlbAndSkinTests` 在纯 C++17 下本地编译运行通过；`MainWindow` 导出菜单 UI 接线待 Qt6 环境联调。
