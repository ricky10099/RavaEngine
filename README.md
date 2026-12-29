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

The libraries in `Externals` are built together with them. PhysX is a large one, so its download is about 200 MB and the first build takes a minute or two. Run `git submodule update --init` and `CreateProject.bat` again after a pull that changes a submodule.

`Externals`のライブラリも一緒にビルドされる。PhysXは大きいため、ダウンロードは約200MBで、最初のビルドは1～2分かかる。サブモジュールが変わったプルの後は、`git submodule update --init`と`CreateProject.bat`をもう一度実行する。

The first scene is chosen in `Game/src/Scenes/StartScene.cpp`.

最初のシーンは`Game/src/Scenes/StartScene.cpp`で決める。

## Scenes
A scene is a JSON file in `Assets/Scenes`. It has the entities and their components, and the behaviour is C++ code in `Game/src/Scenes`. Use the `File` menu of the editor to make, load and save scenes. `Game` reads the same files, so it does not need to be built again after a scene is changed.

シーンは`Assets/Scenes`にあるJSONファイルです。エンティティとコンポーネントはファイルに、動作は`Game/src/Scenes`のC++コードにある。エディタの`File`メニューでシーンの新規作成、読み込み、保存ができる。`Game`も同じファイルを読むので、シーンを変更しても再ビルドは不要です。

* `New` (Ctrl+N), `Load Scene...` (Ctrl+O), `Save` (Ctrl+S), `Save As...` (Ctrl+Shift+S)
* Hold the right mouse button in the `Viewport` panel to look around, and move with W, A, S, D, Q, E | `Viewport`パネルで右ボタンを押しながら見回し、W、A、S、D、Q、Eで移動する
* Click a model or a point light in the `Viewport` panel to select it | `Viewport`パネルでモデルやポイントライトをクリックすると選択できる
* The buttons at the top right of the `Viewport` panel switch between translate (W), rotate (E) and scale (R), and Q hides the gizmo | `Viewport`パネルの右上のボタンで移動（W）、回転（E）、拡大縮小（R）を切り替える。Qでギズモを隠す
* The panels can be docked anywhere, and closed with the X that their tab shows under the mouse. The `Window` menu opens them again. Delete `imgui.ini` to get the first layout back | パネルは自由にドッキングでき、タブにマウスを重ねると出るXで閉じられる。閉じたパネルは`Window`メニューで開ける。`imgui.ini`を削除すると最初の配置に戻る
* The `Assets` panel shows the files of the `Assets` folder. Drag a model (.obj, .fbx) or a sound (.wav, .mp3, .flac) into the `Viewport` or `Scene Hierarchy` panel to make a new entity of it, or into the `Properties` panel to add it to the selected entity. When that has one already, only its file is changed. Pictures can be dragged to its `Material`. Double-click a scene (.json) to load it | `Assets`パネルには`Assets`フォルダのファイルが表示される。モデル（.obj、.fbx）や音（.wav、.mp3、.flac）を`Viewport`か`Scene Hierarchy`パネルにドラッグすると新しいエンティティになり、`Properties`パネルにドラッグすると選択中のエンティティに追加される。すでに持っている場合はファイルだけが変わる。画像は`Material`にドラッグできる。シーン（.json）はダブルクリックで読み込む
* Drag an entity onto another one in the `Scene Hierarchy` panel to make it a child: it moves with its parent and is deleted with it, and its Transform is relative to the parent. Drop it between two entities to change the order, or on the blank to detach it. In code: `hat->SetParent(player);`, `GetWorldPosition()` and `DetachParent()`. A child is not moved by physics | `Scene Hierarchy`パネルでエンティティを別のエンティティの上にドラッグすると子になる。子は親と一緒に動き、一緒に削除され、Transformは親からの相対値になる。エンティティの間にドロップすると順番を変え、空白にドロップすると親から離れる。コードでは`hat->SetParent(player);`、`GetWorldPosition()`、`DetachParent()`。子は物理演算では動かない
* A child can follow a bone of the animated model of its parent, such as a sword in a hand: choose the `Bone` in the `Parent` part of the `Properties` panel, and then move it to the right place with the gizmo. In code: `sword->SetParent(player, "Hand.R");` | 子は親のアニメーションするモデルのボーンに付けられる。手に持つ剣などは、`Properties`パネルの`Parent`で`Bone`を選び、ギズモで位置を合わせる。コードでは`sword->SetParent(player, "Hand.R");`
* Entities with the same model file share it: it is loaded once, and each entity has its own pose and animation | 同じモデルファイルのエンティティはデータを共有する。読み込みは一度だけで、ポーズとアニメーションはエンティティごとに別々
* `Add Component` > `Material` changes how the model of one entity looks, and the other entities with the same file stay as they are. Each material of the model file has a slot with a color and pictures (`Diffuse`, `Normal`, `Roughness`, `Metallic`, `Emissive`): drag a picture from the `Assets` panel to its line, or choose it with `Picture...`. What is not set is as in the model file. `Color` is multiplied with it, and an alpha below 1 makes it transparent. Pictures need a model with UVs. In code: `enemy->AddMaterial()->SetColor({1.0f, 0.3f, 0.3f, 1.0f});`, and `GetComponent<Component::Material>()->slots[0].SetPicture(Material::DIFFUSE_MAP_INDEX, "Assets/Models/Tree/Tree.png");` | `Add Component` > `Material`でエンティティごとにモデルの見た目を変えられる。同じファイルの他のエンティティは変わらない。モデルファイルのマテリアルごとにスロットがあり、色と画像（`Diffuse`、`Normal`、`Roughness`、`Metallic`、`Emissive`）を設定できる。画像は`Assets`パネルからその行にドラッグするか、`Picture...`で選ぶ。設定しないものはモデルファイルのまま。`Color`は掛け合わされ、アルファを1より小さくすると透明になる。画像にはUVのあるモデルが必要。コードでは`enemy->AddMaterial()->SetColor({1.0f, 0.3f, 0.3f, 1.0f});`や`GetComponent<Component::Material>()->slots[0].SetPicture(Material::DIFFUSE_MAP_INDEX, "Assets/Models/Tree/Tree.png");`
* `Freeze Rotation` in the `Rigid Body` part of the `Properties` panel keeps collisions from turning the entity, such as a character that walks into a wall. Its `Physics Material` has the friction and how much it bounces (`Restitution`), and `Combine` is how the values of two colliders that touch become one. An entity keeps the default values until one of them is changed. Move a character by its velocity instead of its Transform, so that walls stop it: `GetComponent<Component::RigidBody>()->SetVelocity({5.0f, 0.0f, 0.0f});` | `Properties`パネルの`Rigid Body`の`Freeze Rotation`は、壁にぶつかったキャラクターなどが衝突で回転するのを防ぐ。`Physics Material`では摩擦と反発（`Restitution`）を設定でき、`Combine`は接触した2つのコライダーの値を1つにする方法。値を変更するまではデフォルト値を使う。キャラクターはTransformではなく速度で動かすと壁で止まる：`GetComponent<Component::RigidBody>()->SetVelocity({5.0f, 0.0f, 0.0f});`
* `Show Collider` and `Show Rigging Bone` in the `Render Setting` panel draw the colliders (blue: static, green: dynamic, yellow: trigger) and the bones | `Render Setting`パネルの`Show Collider`と`Show Rigging Bone`でコライダー（青：静的、緑：動的、黄：トリガー）とボーンを表示する
* A scene can find ways around obstacles on flat ground. `m_navigation.Build(*this, start);` in `Init` divides the ground into cells from the colliders that are not `Dynamic`, `start` is the place of a character, and `NavigationGridSettings` has the size of the grid, of its cells and of the character. After that, `GetScene()->GetNavigation().GetNextPoint(from, to)` is the next point to walk to. Call `Build` again when an obstacle is added or moved. `Show Navigation` in the `Render Setting` panel draws the cells (green: can be reached, red: cannot) | シーンは平らな地面で障害物を避ける道を探せる。`Init`の`m_navigation.Build(*this, start);`は`Dynamic`ではないコライダーから地面をマスに分ける。`start`はキャラクターの位置で、グリッド、マス、キャラクターの大きさは`NavigationGridSettings`で決める。その後、`GetScene()->GetNavigation().GetNextPoint(from, to)`で次に向かう地点が分かる。障害物を追加や移動したら、もう一度`Build`を呼ぶ。`Render Setting`パネルの`Show Navigation`でマスを表示する（緑：行ける、赤：行けない）
* `Add Component` > `Canvas` shows 2D UI on the screen. Its images, texts and buttons are placed from an anchor such as `Top Left`, in pixels of the reference resolution, and `Fill` cuts an image off from the right, such as for an HP bar. The first one of the list is in front, and the names can be dragged to change the order. In code: `GetComponent<Component::Canvas>()->FindImage("HP")->fillAmount = 0.5f;` and `FindText("Score")->text = "Score 100";`. The default font of texts has Chinese, Japanese and English. Buttons work while the scene is playing, and the game does not get the click: `FindButton("Start")->onClick = [] { ... };` in `Init`, or `isClicked` in `Update` | `Add Component` > `Canvas`で画面に2D UIを表示する。画像、テキスト、ボタンは`Top Left`などのアンカーから基準解像度のピクセル単位で配置し、`Fill`でHPバーのように画像を右側から切り取る。リストの一番上のものが手前に表示され、名前をドラッグして順番を変えられる。コードでは`GetComponent<Component::Canvas>()->FindImage("HP")->fillAmount = 0.5f;`や`FindText("Score")->text = "Score 100";`。テキストの標準フォントは中国語、日本語、英語に対応している。ボタンはシーンの再生中に使え、そのクリックはゲームには届かない。`Init`で`FindButton("Start")->onClick = [] { ... };`を設定するか、`Update`で`isClicked`を調べる
* The UI is edited in the `Canvas` panel, next to the `Viewport` panel. Click an element to select it, and click the same place again for the one behind it. Drag it to move it, or its edges and corners to resize it, with Ctrl in steps of 10. Zoom with the mouse wheel, move the view with the right or middle button, and `Fit` shows the whole canvas again | UIは`Viewport`パネルの隣の`Canvas`パネルで編集する。要素はクリックで選択し、同じ場所をもう一度クリックすると後ろの要素を選択する。ドラッグで移動、辺や角のドラッグでサイズを変更でき、Ctrlを押している間は10単位になる。マウスホイールで拡大縮小、右ボタンか中ボタンで表示を移動し、`Fit`で全体の表示に戻る
* With `Space` of the `Canvas` set to `World`, it is shown at its entity instead, such as a name and an HP bar above a character. `Offset` is from the entity to the middle of the bottom edge, and `Width` is the size in meters. It can always face the camera (`Billboard`), keep its size at any distance (`Constant Size`), and be hidden by the objects in front of it (`Hidden By Objects`). Its buttons cannot be clicked | `Canvas`の`Space`を`World`にすると、キャラクターの頭上の名前やHPバーのように、エンティティの位置に表示される。`Offset`はエンティティからキャンバスの下辺の中央までの距離、`Width`はメートル単位の幅。常にカメラを向く（`Billboard`）、距離に関係なく同じ大きさで表示する（`Constant Size`）、手前のオブジェクトに隠れる（`Hidden By Objects`）を選べる。ボタンはクリックできない
* `Show Screen Space UI` in the `Render Setting` panel hides the UI of the `Screen` space in the `Viewport` panel. The game always shows it | `Render Setting`パネルの`Show Screen Space UI`で`Viewport`パネルの`Screen`のUIを隠せる。ゲームでは常に表示される
* The `Directional Light` gives the models shadows, up to 50 m from the camera. `Shadow Resolution` in the `Render Setting` panel makes them sharper or turns them off. In code: `Engine::s_Instance->SetShadowResolution(4096);` | `Directional Light`でモデルに影が付く（カメラから50mまで）。`Render Setting`パネルの`Shadow Resolution`で影の細かさを変えたり、影を消したりできる。コードでは`Engine::s_Instance->SetShadowResolution(4096);`
* `Add Component` > `Audio Source` gives an entity a sound (WAV, MP3 or FLAC). With `3D` it comes from the place of the entity and is heard from the camera, as loud as `Volume` up to `Min Distance` and silent from `Max Distance`. `Play On Start` plays it with the game, and `Listen` plays it in the editor. In code: `GetComponent<Component::AudioSource>()->Play();` | `Add Component` > `Audio Source`でエンティティに音（WAV、MP3、FLAC）を付ける。`3D`にするとエンティティの位置から鳴り、カメラの位置で聞こえる。`Min Distance`までは`Volume`の大きさで、`Max Distance`から聞こえなくなる。`Play On Start`でゲームの開始と同時に再生し、`Listen`でエディタの中で試聴できる。コードでは`GetComponent<Component::AudioSource>()->Play();`
* Music and other sounds are played in code: `AudioSystem::PlayBGM("Assets/Audio/Field.mp3", 1.0f);` repeats it and changes from the last one in 1 second, and `AudioSystem::PlaySE("Assets/Audio/Coin.wav");` plays it once. `AudioSystem::SetVolume(AudioSystem::Group::BGM, 0.5f);` is also for `Master` and `SE`. In the editor they wait until the scene is playing | BGMと効果音はコードで再生する。`AudioSystem::PlayBGM("Assets/Audio/Field.mp3", 1.0f);`は前の曲から1秒で切り替えて繰り返し、`AudioSystem::PlaySE("Assets/Audio/Coin.wav");`は一度だけ再生する。`AudioSystem::SetVolume(AudioSystem::Group::BGM, 0.5f);`は`Master`と`SE`にも使える。エディタではシーンの再生が始まるまで待つ
* The `Log` panel shows the messages of the engine and of the game, such as `LOG_INFO("Score {0}", score);`, and right-click one to copy it. `LOG_TRACE` is only written to the file, which has everything. Each start has its own file in `Logs`, up to 10 MB, and the last 10 are kept. `Game` shows them in its console instead | `Log`パネルにエンジンと`LOG_INFO("Score {0}", score);`などゲームのメッセージが表示され、右クリックでコピーできる。`LOG_TRACE`は、すべてが記録されるファイルだけに書き込まれる。ファイルは起動ごとに`Logs`に作られ（最大10MB）、最新の10回分が残る。`Game`ではコンソールに表示される
* F5: Play with the editor camera | エディタのカメラで再生する
* F6: Play with the camera of the scene | シーンのカメラで再生する

Scene and entity classes used in a scene file have to be registered in `RegisterTypes()` in `StartScene.cpp`.

シーンファイルで使うシーンとエンティティのクラスは、`StartScene.cpp`の`RegisterTypes()`で登録する必要がある。

The code of a scene can create and destroy entities and load another scene at any time, such as in `Update`, `OnTriggerEnter` or `onClick`. Entities are removed, and the scene is changed, when that code is finished.

シーンのコードでは、`Update`、`OnTriggerEnter`、`onClick`などでいつでもエンティティの作成と破棄、別のシーンの読み込みができる。エンティティの削除とシーンの切り替えは、そのコードが終わってから行われる。

```cpp
void Coin::OnTriggerEnter(Rava::Entity* other) {
	Destroy();
}

Rava::Engine::s_Instance->LoadScene(Rava::SceneSerializer::Load("Assets/Scenes/GameScene.json"));
```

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
* [stb_truetype.h](https://github.com/nothings/stb): Load font | フォントの読み込み
* [Chiron GoRound TC](https://github.com/chiron-fonts/chiron-go-round-tc): Default font of the UI (SIL Open Font License 1.1) | UIの標準フォント
* [ufbx](https://github.com/ufbx/ufbx) Load model | モデルの読み込み
* [JSON for Modern C++](https://github.com/nlohmann/json) Scene files | シーンファイル
* [PhysX](https://github.com/NVIDIA-Omniverse/PhysX) Physics engine | 物理演算エンジン
* [miniaudio](https://github.com/mackron/miniaudio) Play sounds | 音の再生
