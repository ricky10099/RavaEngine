# RavaEngine

<p align="center">
  <img width="512" height="512" src="https://github.com/ricky10099/RavaEngine/blob/main/Assets/System/Images/Rava.png">
</p>

Self learning Vulkan API and try to make a game engine.

The name "Rava" takes Lava which related to Vulkan as volcano, and with the R of Ricky which is my name.

Vulkanを独学していて、ゲームエンジンを作ってみます。

"Rava"という名前はLavaとRickyの頭文字を組み合わせです。

## Before Start
Please install vulkan SDK from [Official webpage](https://vulkan.lunarg.com/sdk/home#windows), the version this project using is 1.4.370.

先に[公式サイト](https://vulkan.lunarg.com/sdk/home#windows)からvulkan SDKをインストールしてください。このプロジェクト使っているバージョンは1.4.370です。

## Start
<ins>**1. Download the repository:**</ins>

Clone the repository with `--recursive` to ensure cloning with all the submodules. 

すべてのサブモジュールを確実にクローンするため、`--recursive`でリポジトリをクローンする。

```
git clone --recursive https://github.com/ricky10099/RavaEngine.git
```

If the repository was not cloned with `--recursive`, use `git submodule update --init` to clone the submodules.

`recursive`を使わずにリポジトリをクローンした場合は、`git submodule update --init` を使ってサブモジュールをクローンする。

<ins>**2. Create project:**</ins>

Run `CreateProject.bat` to create project.

`CreateProject.bat`を実行してプロジェクトを作成する。

Open `RavaEngine.sln`. It has three projects: 

`RavaEngine.sln`を開く。プロジェクトは三つある：

* `Engine`: The engine, used by the other two | エンジン本体、他の二つが使う
* `Editor`: Run the scenes with the editor | エディタ付きでシーンを実行する
* `Game`: Run the game without the editor | エディタなしでゲームを実行する

The scenes are in `Game/src/Scenes`. The first scene is chosen in `StartScene.cpp`.

シーンは`Game/src/Scenes`にある。最初のシーンは`StartScene.cpp`で決める。

## Compiling Shader
The Vulkan SDK is required. The shaders in `Engine/Shaders` are compiled when building in Visual Studio.

If you want to compile all shaders manually, run `CompileShaders.bat`.

Vulkan SDKが必要です。`Engine/Shaders`のシェーダは Visual Studio でビルドする時にコンパイルされる。

すべてのシェーダを手動でコンパイルする場合は、`CompileShaders.bat`を実行する。

## External libraries used:
* [Vulkan](https://vulkan.lunarg.com/): Graphic API for rendering | レンダリング用グラフィックAPI
* [GLFW](https://www.glfw.org/): Create window and handle input | ウィンドウの制御と入力の処理
* [glm](https://github.com/g-truc/glm): Mathematics library | 数学ライブラリ
* [Dear ImGui](https://github.com/ocornut/imgui) GUI library | GUIライブラリ
* [stb_image.h](https://github.com/nothings/stb): Load image | 画像の読み込み
* [ufbx](https://github.com/ufbx/ufbx) Load model | モデルの読み込み
* [PhysX](https://github.com/NVIDIA-Omniverse/PhysX) Physics engine | 物理演算エンジン
