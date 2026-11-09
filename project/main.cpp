// ===== 標準ライブラリ =====
#define _USE_MATH_DEFINES       // M_PI などの数学定数を使う
#include <cmath>                // 数学関数(sin, cos など)
#include <cstdint>              // int32_t などの整数型
#include <cassert>              // assert
#include <string>               // 文字列
#include <format>               // 文字列の書式指定
#include <filesystem>           // フォルダ・ファイル操作
#include <fstream>              // ファイル読み書き
#include <sstream>              // 文字列の分解(obj解析)
#include <chrono>               // 時間
#include <vector>               // 可変長配列
#include <list>                 // リスト(パーティクル)
#include <random>               // 乱数

// ===== Windows / DirectX =====
#include <Windows.h>                // Windows API
#include <wrl.h>                    // ComPtr
#include <d3d12.h>                  // DirectX12
#include <dxgi1_6.h>                // DXGI(スワップチェーンなど)
#include <dxgidebug.h>              // DXGIのデバッグ
#include <dxcapi.h>                 // シェーダーコンパイラ
#include <dbghelp.h>                // クラッシュダンプ
#include <strsafe.h>                // 安全な文字列操作
#include <xaudio2.h>                // 音声再生
#define DIRECTINPUT_VERSION 0x0800  // DirectInputのバージョン指定
#include <dinput.h>                 // 入力(DirectInput)

// ===== 外部ライブラリ =====
#include "externals/DirectXTex/DirectXTex.h"    // テクスチャ読み込み
#include "externals/DirectXTex/d3dx12.h"        // DirectX12の補助
#include "externals/imgui/imgui_impl_win32.h"   // ImGui(Windows用)
#include "externals/imgui/imgui_impl_dx12.h"    // ImGui(DirectX12用)

// ===== エンジン =====
#include "base/WinApp.h"                // ウィンドウ
#include "base/DirectXCommon.h"         // DirectX基盤
#include "base/TextureManager.h"        // テクスチャ管理
#include "base/Logger.h"                // ログ出力
#include "base/StringUtility.h"         // 文字列変換
#include "base/D3DResourceLeakChecker.h"// リソースリークの検出
#include "math/MyMath.h"                // 自作数学ライブラリ
#include "camera/DebugCamera.h"         // デバッグカメラ
#include "input/Input.h"                // 入力
#include "2d/SpriteCommon.h"            // スプライト共通部
#include "2d/Sprite.h"                  // スプライト
#include "3d/Object3dCommon.h"          // 3Dオブジェクト共通部
#include "3d/Object3d.h"                // 3Dオブジェクト
#include "3d/ModelManager.h"            // 3Dモデル管理

#include "SrvManager.h"
#include "ImGuiManager.h"

// ===== ライブラリのリンク(.lib は .cpp に書く) =====
#pragma comment(lib, "Dbghelp.lib")     // クラッシュダンプ
#pragma comment(lib, "dxguid.lib")      // DirectXのGUID
#pragma comment(lib, "dxcompiler.lib")  // シェーダーコンパイラ
#pragma comment(lib, "xaudio2.lib")     // 音声再生
#pragma comment(lib, "dinput8.lib")     // DirectInput


#pragma region デバッグ・ログ
// ==============================
// CrashHandlerの登録(ExportDump) 
// ==============================  
static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception) {

	SYSTEMTIME time;
	GetLocalTime(&time);
	wchar_t filePath[MAX_PATH] = { 0 };
	CreateDirectory(L"./Dumps", nullptr);
	StringCchPrintfW(filePath, MAX_PATH, L"./Dumps/%04d-%02d%02d-%02d%02d%02d.dmp",
		time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
	HANDLE dumpFileHandle = CreateFile(filePath, GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_WRITE | FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	DWORD processId = GetCurrentProcessId();
	DWORD threadId = GetCurrentThreadId();
	MINIDUMP_EXCEPTION_INFORMATION minidumpInformation{ 0 };
	minidumpInformation.ThreadId = threadId;
	minidumpInformation.ExceptionPointers = exception;
	minidumpInformation.ClientPointers = TRUE;
	MiniDumpWriteDump(GetCurrentProcess(), processId, dumpFileHandle,
		MiniDumpNormal, &minidumpInformation, nullptr, nullptr);

	return EXCEPTION_EXECUTE_HANDLER;
}

// ==============================================
// ログファイルを生成して書き込み用ストリームを返す関数 
// ============================================== 
std::ofstream InitializeLogFile() {
	std::filesystem::create_directory("logs");
	std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
	std::chrono::time_point<std::chrono::system_clock, std::chrono::seconds>
		nowSeconds = std::chrono::time_point_cast<std::chrono::seconds>(now);
	std::chrono::zoned_time localTime{ std::chrono::current_zone(), nowSeconds };
	std::string dateString = std::format("{:%Y%m%d_%H%M%S}", localTime);
	std::string logFilePath = std::string("logs/") + dateString + ".log";
	std::ofstream logStream(logFilePath);
	return logStream;
}
#pragma endregion


#pragma region グローバル変数
// 3Dの Transform
Transform transform{ { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } };
// カメラの Transform
Transform cameraTransform{ { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, -10.0f } };
// スプライトの Transform
Transform transformSprite{ { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } };
// スプライトの UV 変換用 Transform
Transform uvTransformSprite{
	{ 1.0f, 1.0f, 1.0f }, // スケール
	{ 0.0f, 0.0f, 0.0f }, // 回転
	{ 0.0f, 0.0f, 0.0f }  // 平行移動
};
#pragma endregion


#pragma region 描画用の構造体
// Lighting方式の定義
enum LightingType {
	Lighting_None = 0,       // Lightingなし  
	Lighting_Lambert = 1,    // Lambert
	Lighting_HalfLambert = 2 // Half Lambert
};

// Material構造体の定義 
struct Material {
	Vector4 color;
	int32_t lightingType;  // enableLighting から lightingType に変更
	float padding[3];      // Alignmentを満たすための余白
	Matrix4x4 uvTransform; // UV変換行列
	float shininess;       // 光沢度
};

// TransformationMatrix構造体の定義
struct TransformationMatrix {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Matrix4x4 WorldInverseTranspose;
};

// DirectionalLight構造体の定義 
struct DirectionalLight {
	Vector4 color;      // ライトの色 
	Vector3 direction;  // ライトの向き（単位ベクトル）
	float intensity;    // 輝度（明るさ） 
};

// カメラ位置をGPUへ送る構造体
struct CameraForGPU {
	Vector3 worldPosition;
};

// 点光源構造体
struct PointLight {
	Vector4 color;       // 点光源の色 
	Vector3 position;    // 点光源の位置
	float intensity;     // 点光源の強度
	float radius;        // 点光源の有効範囲
	float decay;         // 減衰係数
	float padding[2];    // パディング
};

// スポットライト構造体
struct SpotLight {
	Vector4 color;     // スポットライトの色
	Vector3 position;  // スポットライトの位置
	float intensity;   // スポットライトの強度
	Vector3 direction; // スポットライトの方向
	float distance;    // スポットライトの有効距離
	float decay;       // 減衰係数
	float cosAngle;    // スポットライトの角度（ラジアン）
	float cosFalloffStart; // Falloff開始角度（ラジアンのcos) 
	float padding[2];  // パディング BlendMode
};

enum BlendMode {
	// 0: ブレンドなし
	kBlendModeNone,
	// 1: 通常のαブレンド
	kBlendModeNormal,
	// 2: 加算合成
	kBlendModeAdd,
	// 3: 減算合成
	kBlendModeSubtract,
	// 4: 乗算合成
	kBlendModeMultiply,
	// 5: スクリーン合成
	kBlendModeScreen,
	// 利用してはいけない
	kCountOfBlendModes,
};
// ブレンドモードごとのパイプラインステートを保持する配列
Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineStates[kCountOfBlendModes];
#pragma endregion


#pragma region モデル読み込み
// MaterialData構造体の定義
struct MaterialData
{
	std::string textureFilePath;
};

// ==================================================== 
// mtlファイルを読み込む関数
// ====================================================
MaterialData LoadMaterialTemplateFile(const std::string& directoryPath, const std::string& filename)
{
	// 1. 中で必要となる変数の宣言
	MaterialData materialData; // 構築するMaterialData
	std::string line; // ファイルから読み込む1行分

	// 2. ファイルを開く
	std::ifstream file(directoryPath + "/" + filename); // ファイルを開く
	assert(file.is_open()); // ファイルが開けなかった場合はアサートで止める

	// 3. 実際にファイルを読み、MaterialDataを構築していく
	while (std::getline(file, line)) {
		std::string identifier;
		std::istringstream s(line);
		s >> identifier;

		// identifierに応じた処理
		if (identifier == "map_Kd") {
			std::string textureFilename;
			s >> textureFilename;

			// 連結してファイルパスにする
			materialData.textureFilePath = directoryPath + "/" + textureFilename;
		}
	}

	// 4. MaterialDataを返す 
	return materialData;
}

// メッシュ単体のデータを保持する構造体
struct MeshData {
	std::vector<VertexData> vertices;
	MaterialData material;

	// DirectX 12 描画用リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource;
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};
};

// モデル全体の構造体（複数のメッシュをまとめる） 
struct ModelData {
	std::vector<MeshData> meshes;
};

// ====================================================
// OBJファイルを読み込む関数
// ====================================================
ModelData LoadObjFile(const std::string& directoryPath, const std::string& filename)
{
	// 1. 必要な変数を宣言
	ModelData modelData;              // 読み込んだ結果を格納する構造体 
	std::vector<Vector4> positions;   // v（位置）データ
	std::vector<Vector3> normals;     // vn（法線）データ
	std::vector<Vector2> texcoords;   // vt（テクスチャ座標）データ
	std::string line;                 // ファイルから読み込む1行分

	// 2. ファイルを開く
	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());

	MeshData currentMesh; // 現在読み込み中のメッシュ

	// 3. ファイルを読み込み、ModelDataを構築
	while (std::getline(file, line)) {
		std::string identifier;
		std::istringstream s(line);
		s >> identifier; // 先頭の識別子を読む

		// identifier に応じた処理
		if (identifier == "v") { // 位置情報
			Vector4 position;
			s >> position.x >> position.y >> position.z;
			position.w = 1.0f;
			positions.push_back(position);
		}
		else if (identifier == "vt") { // テクスチャ座標
			Vector2 texcoord;
			s >> texcoord.x >> texcoord.y;
			texcoord.y = 1.0f - texcoord.y;
			texcoords.push_back(texcoord);
		}
		else if (identifier == "vn") { // 法線情報
			Vector3 normal;
			s >> normal.x >> normal.y >> normal.z;
			normals.push_back(normal);
		}
		else if (identifier == "mtllib") { // mtlファイルの指定
			std::string materialFilename;
			s >> materialFilename;
			// mtlファイルを解析してテクスチャパス等を取得 
			currentMesh.material = LoadMaterialTemplateFile(directoryPath, materialFilename);
		}
		else if (identifier == "usemtl") { // マテリアルの切り替え
			// 既に頂点データが入っている場合は、前のメッシュとして登録してリセット
			if (!currentMesh.vertices.empty()) {
				modelData.meshes.push_back(currentMesh);
				currentMesh = MeshData();
			}

			std::string materialName;
			s >> materialName;
			// 必要に応じて mtl から読み込んだマテリアル情報を割当
		}
		else if (identifier == "f") { // 面情報

			VertexData triangle[3]; // 三角形の頂点データを格納する配列

			for (int32_t faceVertex = 0; faceVertex < 3; ++faceVertex) {
				std::string vertexDefinition;
				s >> vertexDefinition;

				std::istringstream v(vertexDefinition);
				uint32_t elementIndices[3];
				for (int32_t element = 0; element < 3; ++element) {
					std::string index;
					std::getline(v, index, '/'); // "/"で区切ってインデックスを読む
					elementIndices[element] = std::stoi(index);
				}

				// インデックスから実際のデータを取得
				Vector4 position = positions[elementIndices[0] - 1];
				Vector2 texcoord = texcoords[elementIndices[1] - 1];
				Vector3 normal = normals[elementIndices[2] - 1];

				// 左手座標系から右手座標系に変換するために、X軸の符号を反転
				position.x *= -1.0f;
				normal.x *= -1.0f;

				triangle[faceVertex] = { position, texcoord, normal };
			}

			// 現在のメッシュに頂点を追加
			currentMesh.vertices.push_back(triangle[2]);
			currentMesh.vertices.push_back(triangle[1]);
			currentMesh.vertices.push_back(triangle[0]);
		}
	}

	// 最後のメッシュを追加
	if (!currentMesh.vertices.empty()) {
		modelData.meshes.push_back(currentMesh);
	}

	return modelData;
}
#pragma endregion


#pragma region 音声
// =====================
// WAVEファイル用構造体
// =====================
struct ChunkHeader { // チャンク毎のID 
	char id[4];      // チャンクサイズ
	int32_t size;
};

// RIFFヘッダチャンク 
struct RiffHeader {
	ChunkHeader chunk; // RIFF
	char type[4];      // WAVE
};

// FMTヘッダチャンク
struct FormatChunk {
	ChunkHeader chunk; // "fmt"
	WAVEFORMATEX fmt;  // 波形フォーマット
};

// =====================
// 音声データ
// =====================
struct SoundData
{
	// 波形フォーマット
	WAVEFORMATEX wfex;
	// バッファの先頭アドレス
	BYTE* pBuffer;
	// バッファのサイズ
	unsigned int bufferSize;
};

// =====================
// 音声データ読み込み関数
// =====================
SoundData SoundLoadWave(const char* filename) {
	// 1. ファイルを開く
	std::ifstream file;
	file.open(filename, std::ios_base::binary);
	assert(file.is_open());

	// 2. RIFFヘッダーの読み込み
	RiffHeader riff;
	file.read((char*)&riff, sizeof(riff));
	// ファイルがRIFFかチェック
	if (strncmp(riff.chunk.id, "RIFF", 4) != 0) {
		assert(false);
	}
	// タイプがWAVEかチェック　
	if (strncmp(riff.type, "WAVE", 4) != 0) {
		assert(false);
	}

	// 3. Formatチャンクの読み込み　
	FormatChunk format = {};
	file.read((char*)&format, sizeof(ChunkHeader));
	if (strncmp(format.chunk.id, "fmt ", 4) != 0) {
		assert(false);
	}
	// チャンク本体の読み込み
	assert(format.chunk.size <= sizeof(format.fmt));
	file.read((char*)&format.fmt, format.chunk.size);

	// 4. Dataチャンクの読み込み
	ChunkHeader data;
	file.read((char*)&data, sizeof(data));
	// JUNKチャンク等をスキップする処理（必要に応じて）　
	while (strncmp(data.id, "data", 4) != 0) {
		file.seekg(data.size, std::ios_base::cur);
		file.read((char*)&data, sizeof(data));
	}

	// 5. 波形データの読み込み
	BYTE* pBuffer = new BYTE[data.size];
	file.read((char*)pBuffer, data.size);

	// 6. Waveファイルを閉じる
	file.close();

	// 7. 戻り値の作成
	SoundData soundData = {};
	soundData.wfex = format.fmt;
	soundData.pBuffer = pBuffer;
	soundData.bufferSize = data.size;

	return soundData;
}

// =====================
// 音声データ解放関数
// =====================
void SoundUnload(SoundData* soundData) {
	// バッファのメモリを解放
	delete[] soundData->pBuffer;

	soundData->pBuffer = 0;
	soundData->bufferSize = 0;
	soundData->wfex = {};
}

// =====================
// 音声再生関数
// =====================　
void SoundPlayWave(IXAudio2* xAudio2, const SoundData& soundData) {
	HRESULT result;

	// 波形フォーマットをもとにSoundVoiceの生成
	IXAudio2SourceVoice* pSourceVoice = nullptr;
	result = xAudio2->CreateSourceVoice(&pSourceVoice, &soundData.wfex);
	assert(SUCCEEDED(result));

	// 再生する波形データの設定
	XAUDIO2_BUFFER buf{};
	buf.pAudioData = soundData.pBuffer;
	buf.AudioBytes = soundData.bufferSize;
	buf.Flags = XAUDIO2_END_OF_STREAM;

	// 波形データの再生
	result = pSourceVoice->SubmitSourceBuffer(&buf);
	result = pSourceVoice->Start();
}
#pragma endregion


#pragma region オブジェクト
// ====================================================
// オブジェクトデータをまとめる構造体  
// ====================================================
struct ObjectData {
	Transform transform;                                // 個別のSTR
	Microsoft::WRL::ComPtr<ID3D12Resource> wvpResource; // 個別のWVPバッファ
	TransformationMatrix* wvpData = nullptr;            // マップ用ポインタ
	ModelData modelData;                                // OBJデータ
	ID3D12Resource* vertexResource;                     // 頂点バッファ
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView;          // 頂点バッファビュー
};
// オブジェクトの個数
const int kNumObjects = 4;
std::vector<ObjectData> objects(kNumObjects);
#pragma endregion


#pragma region パーティクル
// ====================================================
// ParticleForGPU構造体 　
// ====================================================
struct ParticleForGPU {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Vector4 color;
};

// ====================================================
// Particle構造体
// ====================================================
struct Particle {
	Transform transform; // 位置・回転・拡縮
	Vector3 velocity;    // 速度 (m/s)  
	Vector4 color;       // 色 MakeNewParticle関数でランダムに決定する 　
	float lifeTime;      // 生存可能な時間 (秒)
	float currentTime;   // 発生してからの経過時間 (秒)
};

// ===========================
// パーティクル生成関数
// =========================== 
Particle MakeNewParticle(std::mt19937& randomEngine, const Vector3& translate) {
	// 位置と速度を [-1, 1] でランダムに設定
	std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);
	Particle particle;
	particle.transform.scale = { 1.0f, 1.0f, 1.0f };
	particle.transform.rotate = { 0.0f, 0.0f, 0.0f };
	//particle.transform.translate = { distribution(randomEngine), distribution(randomEngine), distribution(randomEngine) };
	//particle.velocity = { distribution(randomEngine), distribution(randomEngine), distribution(randomEngine) };
	// 基準位置 + ランダムなずれ
	Vector3 randomTranslate{ distribution(randomEngine), distribution(randomEngine), distribution(randomEngine) };
	particle.transform.translate = {
		translate.x + randomTranslate.x,
		translate.y + randomTranslate.y,
		translate.z + randomTranslate.z };

	// 色をランダムに設定（0.0f ～ 1.0f）
	std::uniform_real_distribution<float> distColor(0.0f, 1.0f);
	particle.color = { distColor(randomEngine), distColor(randomEngine), distColor(randomEngine), 1.0f };

	// 生存時間をランダムに設定（1秒 ～ 3秒）　 
	std::uniform_real_distribution<float> distTime(1.0f, 3.0f);
	particle.lifeTime = distTime(randomEngine);
	particle.currentTime = 0.0f;

	return particle;
}

// ===========================
// Particleを発生させる装置
// ===========================
struct Emitter {
	Transform transform;   // エミッタのTransform
	uint32_t count;        // 発生数
	float frequency;       // 発生頻度
	float frequencyTime;   // 頻度用時刻
};

// Emitterの設定どおりに、Particleを作ってlistで返す
std::list<Particle> Emit(const Emitter& emitter, std::mt19937& randomEngine) {
	std::list<Particle> particles;
	for (uint32_t count = 0; count < emitter.count; ++count) {
		particles.push_back(MakeNewParticle(randomEngine, emitter.transform.translate));
	}
	return particles;
}

// AABB構造体
struct AABB {
	Vector3 min; // 最小点
	Vector3 max; // 最大点
};

// AccelerationField構造体
struct AccelerationField {
	Vector3 acceleration; // 加速度
	AABB area;            // 範囲 (AABB)
};

// 点がAABBの範囲内に入っているか判定する関数
bool IsCollision(const AABB& aabb, const Vector3& point) {
	return (point.x >= aabb.min.x && point.x <= aabb.max.x) &&
		(point.y >= aabb.min.y && point.y <= aabb.max.y) &&
		(point.z >= aabb.min.z && point.z <= aabb.max.z);
}
#pragma endregion


#pragma region キーボード
// ===========================
// キーボードの状態を保持する変数 
// ===========================
BYTE key[256] = {};     // 今フレームのキー状態
BYTE keyPre[256] = {};  // 前フレームのキー状態

//  キーを押した状態か（押しっぱなし）
bool IsPressKey(uint8_t keyCode) {
	return (key[keyCode] & 0x80) != 0;
}

//  キーを離した状態か（離しっぱなし）
bool IsReleaseKey(uint8_t keyCode) {
	return (key[keyCode] & 0x80) == 0;
}

// キーを押した瞬間か（トリガー）
bool IsTriggerKey(uint8_t keyCode) {
	return ((key[keyCode] & 0x80) != 0) && ((keyPre[keyCode] & 0x80) == 0);
}

//  キーを離した瞬間か
bool IsReleaseTriggerKey(uint8_t keyCode) {
	return ((key[keyCode] & 0x80) == 0) && ((keyPre[keyCode] & 0x80) != 0);
}
#pragma endregion


// ====================================================
// ---------- Windowsアプリのエントリーポイント ---------  
// ====================================================
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
	D3DResourceLeakChecker leakCheck;

#pragma region 基盤システムの初期化
	// ====================================================
	// ポインタ置き場　
	// ==================================================== 
	// 基盤　
	WinApp* winApp = nullptr;
	DirectXCommon* dxCommon = nullptr;
	Input* input = nullptr;
	// 共通部
	SpriteCommon* spriteCommon = nullptr;
	Object3dCommon* object3dCommon = nullptr;
	// 3Dオブジェクト
	Object3d* object3d = nullptr;
	Object3d* object3d2 = nullptr;

	// ====================================================
	// デバッグ・ログ
	// ====================================================
	// クラッシュ時にダンプを出力する
	SetUnhandledExceptionFilter(ExportDump);
	// ログシステムの制作
	std::ofstream logFile = InitializeLogFile();

	// ====================================================
	// ウィンドウ・DirectX
	// ====================================================
	// WindowsAPIの初期化
	winApp = new WinApp();
	winApp->Initialize();
	// DirectXの初期化　
	dxCommon = new DirectXCommon();
	dxCommon->Initialize(winApp);
	// SRVマネージャーの初期化
	SrvManager* srvManager = nullptr;
	srvManager = new SrvManager();
	srvManager->Initialize(dxCommon);
	// ImGuiマネージャーの初期化
	ImGuiManager* imGuiManager = nullptr;
	imGuiManager = new ImGuiManager();
	imGuiManager->Initialize(winApp, dxCommon, srvManager);
	// DirectX 12 デバイスとコマンドリストの取得
	ID3D12Device* device = dxCommon->GetDevice();
	ID3D12GraphicsCommandList* commandList = dxCommon->GetCommandList();

	// ====================================================
	// 入力
	// ====================================================
	// DirectInputの初期化
	input = new Input();
	input->Initialize(winApp);

	// ====================================================
	// 音声
	// ====================================================
	// XAudio2の初期化
	Microsoft::WRL::ComPtr<IXAudio2> xAudio2;
	IXAudio2MasteringVoice* masterVoice = nullptr;
	HRESULT result = XAudio2Create(&xAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);
	// マスターボイスを生成
	result = xAudio2->CreateMasteringVoice(&masterVoice);

	// ====================================================
	// テクスチャ
	// ====================================================
	// テクスチャマネージャの初期化
	TextureManager::GetInstance()->Initialize(dxCommon, srvManager);
	// スプライト用テクスチャの読み込み
	TextureManager::GetInstance()->LoadTexture("Resources/uvChecker.png");
	TextureManager::GetInstance()->LoadTexture("Resources/monsterBall.png");

	// ====================================================
	// 共通部
	// ====================================================
	// スプライト共通部の初期化
	spriteCommon = new SpriteCommon;
	spriteCommon->Initialize(dxCommon);
	// 3Dオブジェクト共通部の初期化
	object3dCommon = new Object3dCommon();
	object3dCommon->Initialize(dxCommon);
	// 3Dモデルマネージャの初期化
	ModelManager::GetInstance()->Initialize(dxCommon);

	// ====================================================
	// カメラ
	// ====================================================
	// デバックカメラの初期化   
	DebugCamera debugCamera;
	debugCamera.Initialize(input->GetMouseDevice());

	// ====================================================
	// 設定フラグ(ImGuiで切り替える用)
	// ====================================================
	bool useDebugCamera = false;      // デバッグカメラ有効フラグ
	bool useBillboard = true;         // パーティクルのビルボード有効フラグ
	bool isUpdate = true;             // パーティクルの更新フラグ
	float particleRotateZ = 0.0f;     // Z軸回転有効フラグ
	bool useAccelerationField = true; // 加速フィールドを使うか
#pragma endregion


#pragma region パイプラインの作成
#pragma region 共通の設定
	// ----- InputLayout の設定 -----   
	D3D12_INPUT_ELEMENT_DESC inputElementDescs[3] = {};
	// 位置情報
	inputElementDescs[0].SemanticName = "POSITION";
	inputElementDescs[0].SemanticIndex = 0;
	inputElementDescs[0].Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	inputElementDescs[0].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;
	
	// テクスチャ座標
	inputElementDescs[1].SemanticName = "TEXCOORD";
	inputElementDescs[1].SemanticIndex = 0;
	inputElementDescs[1].Format = DXGI_FORMAT_R32G32_FLOAT;
	inputElementDescs[1].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;
	
	// 法線 
	inputElementDescs[2].SemanticName = "NORMAL";
	inputElementDescs[2].SemanticIndex = 0;
	inputElementDescs[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	inputElementDescs[2].AlignedByteOffset = D3D12_APPEND_ALIGNED_ELEMENT;
	
	// まとめる
	D3D12_INPUT_LAYOUT_DESC inputLayoutDesc{};
	inputLayoutDesc.pInputElementDescs = inputElementDescs;
	inputLayoutDesc.NumElements = _countof(inputElementDescs);
	
	// ====================================================
	// BlendState(ブレンドなし)
	// ====================================================
	D3D12_BLEND_DESC blendDesc{};
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

	// ====================================================
	// RasterizerState(ポリゴンの塗り方)
	// ====================================================
	D3D12_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK; // 背面をカリング
	rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID; // ポリゴンは塗りつぶす
#pragma endregion


#pragma region 3D用パイプライン
	// ====================================================
	// 3D用 ルートシグネチャ
	// ====================================================
	HRESULT hr;
	D3D12_ROOT_SIGNATURE_DESC descriptionRootSignature{};
	descriptionRootSignature.Flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
	
	// テクスチャ用の DescriptorRange(t0)  
	D3D12_DESCRIPTOR_RANGE descriptorRange[1] = {};
	descriptorRange[0].BaseShaderRegister = 0;
	descriptorRange[0].NumDescriptors = 1;
	descriptorRange[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRange[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	// RootParameter作成 
	D3D12_ROOT_PARAMETER rootParameters[7] = {};
	// 座標変換行列
	rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
	rootParameters[0].Descriptor.ShaderRegister = 0;
	// マテリアル用
	rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[1].Descriptor.ShaderRegister = 0;
	descriptionRootSignature.pParameters = rootParameters;
	descriptionRootSignature.NumParameters = _countof(rootParameters);
	// テクスチャ用
	rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[2].DescriptorTable.pDescriptorRanges = descriptorRange;
	rootParameters[2].DescriptorTable.NumDescriptorRanges = _countof(descriptorRange);
	// 平行光源用 
	rootParameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[3].Descriptor.ShaderRegister = 1;
	// カメラ用 
	rootParameters[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[4].Descriptor.ShaderRegister = 2;
	// PointLight用 
	rootParameters[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[5].Descriptor.ShaderRegister = 3;
	// SpotLight用 
	rootParameters[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[6].Descriptor.ShaderRegister = 4;


	// サンプラー(s0) 
	D3D12_STATIC_SAMPLER_DESC staticSamplers[1] = {};
	staticSamplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
	staticSamplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
	staticSamplers[0].MaxLOD = D3D12_FLOAT32_MAX;
	staticSamplers[0].ShaderRegister = 0;
	staticSamplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	descriptionRootSignature.pStaticSamplers = staticSamplers;
	descriptionRootSignature.NumStaticSamplers = _countof(staticSamplers);

	// シリアライズしてバイナリにする  
	ID3DBlob* signatureBlob = nullptr;
	ID3DBlob* errorBlob = nullptr;
	hr = D3D12SerializeRootSignature(
		&descriptionRootSignature,
		D3D_ROOT_SIGNATURE_VERSION_1,
		&signatureBlob,
		&errorBlob
	);
	if (FAILED(hr)) {
		Logger::Log(reinterpret_cast<char*>(errorBlob->GetBufferPointer()));
		assert(false);
	}
	// 生成  
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature;
	hr = device->CreateRootSignature(
		0,
		signatureBlob->GetBufferPointer(),
		signatureBlob->GetBufferSize(),
		IID_PPV_ARGS(&rootSignature)
	);
	assert(SUCCEEDED(hr));


	// ====================================================
	// 3D用 シェーダーのコンパイル
	// ====================================================
	// 頂点シェーダー
	Microsoft::WRL::ComPtr<IDxcBlob> vertexShaderBlob =
		dxCommon->CompileShader(L"Resources/shaders/Object3D.VS.hlsl",
			L"vs_6_0");
	assert(vertexShaderBlob != nullptr);
	// ピクセルシェーダー
	Microsoft::WRL::ComPtr<IDxcBlob> pixelShaderBlob =
		dxCommon->CompileShader(L"Resources/shaders/Object3D.PS.hlsl",
			L"ps_6_0");
	assert(pixelShaderBlob != nullptr);

	// ====================================================
	// 3D用 PSO(ブレンドモードの数だけ作る)
	// ====================================================
	for (uint32_t i = 0; i < kCountOfBlendModes; ++i) {
		// --- BlendState(共通部分) ---
		D3D12_BLEND_DESC blendDesc{};
		blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		blendDesc.RenderTarget[0].BlendEnable = true;
		blendDesc.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_SRC_ALPHA;
		blendDesc.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
		blendDesc.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ONE;

		// --- BlendState(ブレンドモードごと) ---
		switch (i) {
			// ブレンドなし
		case kBlendModeNone: 
			blendDesc.RenderTarget[0].BlendEnable = false;
			break;
			// 通常αブレンド
		case kBlendModeNormal:  
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
			break;
			// 加算合成
		case kBlendModeAdd: 
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
			break;
			// 減算合成
		case kBlendModeSubtract: 
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_REV_SUBTRACT;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
			break;
			// 乗算合成
		case kBlendModeMultiply: 
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_DEST_COLOR;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ZERO;
			break;
			// スクリーン合成
		case kBlendModeScreen: 
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_INV_DEST_COLOR;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
			break;

		} 

		// --- DepthStencilState(深度) ---
		D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
		depthStencilDesc.DepthEnable = true;                                 // 深度テストを有効化 
		depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;        // 深度値を書き込む
		depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
		depthStencilDesc.StencilEnable = false;
		depthStencilDesc.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
		depthStencilDesc.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;

		// --- PSOの設定をまとめる ---
		D3D12_GRAPHICS_PIPELINE_STATE_DESC graphicsPipelineStateDesc{};
		graphicsPipelineStateDesc.pRootSignature = rootSignature.Get();
		graphicsPipelineStateDesc.InputLayout = inputLayoutDesc;
		graphicsPipelineStateDesc.VS = {
		vertexShaderBlob->GetBufferPointer(),
		vertexShaderBlob->GetBufferSize()
		};
		graphicsPipelineStateDesc.PS = {
		pixelShaderBlob->GetBufferPointer(),
		pixelShaderBlob->GetBufferSize()
		};
		graphicsPipelineStateDesc.BlendState = blendDesc;
		graphicsPipelineStateDesc.RasterizerState = rasterizerDesc;

		// DepthStencilの設定 
		graphicsPipelineStateDesc.DepthStencilState = depthStencilDesc;
		graphicsPipelineStateDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
		graphicsPipelineStateDesc.NumRenderTargets = 1;
		graphicsPipelineStateDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
		graphicsPipelineStateDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		graphicsPipelineStateDesc.SampleDesc.Count = 1;
		graphicsPipelineStateDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

		// --- PSOの生成 ---
		hr = device->CreateGraphicsPipelineState(
			&graphicsPipelineStateDesc,
			IID_PPV_ARGS(&graphicsPipelineStates[i])
		);
		assert(SUCCEEDED(hr));
	}
#pragma endregion


#pragma region パーティクル用パイプライン
	// ====================================================
	// パーティクル用 ルートシグネチャ
	// ====================================================
	D3D12_ROOT_SIGNATURE_DESC descriptionRootSignatureParticle{};
	descriptionRootSignatureParticle.Flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	// インスタンシング用の DescriptorRange(VS / t0)
	D3D12_DESCRIPTOR_RANGE descriptorRangeForInstancing[1] = {};
	descriptorRangeForInstancing[0].BaseShaderRegister = 0;
	descriptorRangeForInstancing[0].NumDescriptors = 1;
	descriptorRangeForInstancing[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRangeForInstancing[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	// RootParameter(3つ)
	D3D12_ROOT_PARAMETER rootParametersParticle[3] = {};
	// [0] Instancing用 StructuredBuffer (VertexShader / t0)
	rootParametersParticle[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParametersParticle[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
	rootParametersParticle[0].DescriptorTable.pDescriptorRanges = descriptorRangeForInstancing;
	rootParametersParticle[0].DescriptorTable.NumDescriptorRanges = _countof(descriptorRangeForInstancing);
	// [1] マテリアル用 (PixelShader / b0)
	rootParametersParticle[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParametersParticle[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersParticle[1].Descriptor.ShaderRegister = 0;
	// [2] テクスチャ用 (PixelShader / t0)  ※既存の descriptorRange を使う
	rootParametersParticle[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParametersParticle[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersParticle[2].DescriptorTable.pDescriptorRanges = descriptorRange;
	rootParametersParticle[2].DescriptorTable.NumDescriptorRanges = _countof(descriptorRange);
	descriptionRootSignatureParticle.pParameters = rootParametersParticle;
	descriptionRootSignatureParticle.NumParameters = _countof(rootParametersParticle);

	// サンプラー
	descriptionRootSignatureParticle.pStaticSamplers = staticSamplers;
	descriptionRootSignatureParticle.NumStaticSamplers = _countof(staticSamplers);

	// シリアライズして生成
	ID3DBlob* signatureBlobParticle = nullptr;
	ID3DBlob* errorBlobParticle = nullptr;
	hr = D3D12SerializeRootSignature(
		&descriptionRootSignatureParticle,
		D3D_ROOT_SIGNATURE_VERSION_1,
		&signatureBlobParticle,
		&errorBlobParticle
	);
	if (FAILED(hr)) {
		Logger::Log(reinterpret_cast<char*>(errorBlobParticle->GetBufferPointer()));
		assert(false);
	}

	// 生成
	Microsoft::WRL::ComPtr<ID3D12RootSignature> particleRootSignature;
	hr = device->CreateRootSignature(
		0,
		signatureBlobParticle->GetBufferPointer(),
		signatureBlobParticle->GetBufferSize(),
		IID_PPV_ARGS(&particleRootSignature)
	);
	assert(SUCCEEDED(hr));

	// ====================================================
	// パーティクル用 シェーダーのコンパイル
	// ====================================================
	// 頂点シェーダー
	Microsoft::WRL::ComPtr<IDxcBlob> particleVertexShaderBlob =
		dxCommon->CompileShader(L"Resources/shaders/Particle.VS.hlsl",
			L"vs_6_0");
	assert(particleVertexShaderBlob != nullptr);
	// ピクセルシェーダー
	Microsoft::WRL::ComPtr<IDxcBlob> particlePixelShaderBlob =
		dxCommon->CompileShader(L"Resources/shaders/Particle.PS.hlsl",
			L"ps_6_0");
	assert(particlePixelShaderBlob != nullptr);

	// ====================================================
	// パーティクル用 PSO
	// ====================================================
	// --- BlendState(加算合成) ---
	D3D12_BLEND_DESC particleBlendDesc{};
	particleBlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL; // RGBAのどこに書き込むか
	particleBlendDesc.RenderTarget[0].BlendEnable = true;                                   // ブレンドの有無
	particleBlendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;                     // ソースのブレンド係数
	particleBlendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;                         // ブレンドの演算方法 
	particleBlendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;                          // デスティネーションのブレンド係数  (確認用)D3D12_BLEND_INV_SRC_ALPHA
	particleBlendDesc.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;                      // αの描く側の係数
	particleBlendDesc.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;                    // αの組み合わせ方
	particleBlendDesc.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;                    // αの背景側の係数

	// --- DepthStencilState(深度は書き込まない) ---
	D3D12_DEPTH_STENCIL_DESC particleDepthStencilDesc{};
	particleDepthStencilDesc.DepthEnable = true; // 深度テストを有効化 
	particleDepthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	particleDepthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

	// --- PSOの設定をまとめる ---
	D3D12_GRAPHICS_PIPELINE_STATE_DESC particlePsoDesc{};
	particlePsoDesc.pRootSignature = particleRootSignature.Get();
	particlePsoDesc.InputLayout = inputLayoutDesc;
	particlePsoDesc.VS = { particleVertexShaderBlob->GetBufferPointer(), particleVertexShaderBlob->GetBufferSize() };
	particlePsoDesc.PS = { particlePixelShaderBlob->GetBufferPointer(), particlePixelShaderBlob->GetBufferSize() };
	particlePsoDesc.BlendState = particleBlendDesc;
	particlePsoDesc.RasterizerState = rasterizerDesc;
	particlePsoDesc.DepthStencilState = particleDepthStencilDesc;
	particlePsoDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
	particlePsoDesc.NumRenderTargets = 1;
	particlePsoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	particlePsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	particlePsoDesc.SampleDesc.Count = 1;
	particlePsoDesc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

	// --- PSOの生成 ---
	Microsoft::WRL::ComPtr<ID3D12PipelineState> particlePipelineState;
	hr = device->CreateGraphicsPipelineState(&particlePsoDesc, IID_PPV_ARGS(&particlePipelineState));
	assert(SUCCEEDED(hr));

#pragma endregion
#pragma endregion

#pragma region リソースの作成
#pragma region 3Dモデル(頂点データ)
	// ====================================================
	// パーティクル用の四角形(objを使わずコードで作る)
	// ====================================================
	// 四角形(Primitive)をコード上で構築する
	ModelData particleQuadModel;
	{
		MeshData quad;
		// 左上, 右上, 左下 / 左下, 右上, 右下（時計回り＝表） 
		quad.vertices.push_back({ { -1.0f,  1.0f, 0.0f, 1.0f },{ 0.0f, 0.0f },{ 0.0f, 0.0f, -1.0f } });
		quad.vertices.push_back({ { 1.0f,  1.0f, 0.0f, 1.0f },{ 1.0f, 0.0f },{ 0.0f, 0.0f, -1.0f } });
		quad.vertices.push_back({ { -1.0f, -1.0f, 0.0f, 1.0f },{ 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f } });
		quad.vertices.push_back({ { -1.0f, -1.0f, 0.0f, 1.0f },{ 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f } });
		quad.vertices.push_back({ { 1.0f,  1.0f, 0.0f, 1.0f },{ 1.0f, 0.0f },{ 0.0f, 0.0f, -1.0f } });
		quad.vertices.push_back({ { 1.0f, -1.0f, 0.0f, 1.0f },{ 1.0f, 1.0f },{ 0.0f, 0.0f, -1.0f } });
		// テクスチャ
		quad.material.textureFilePath = "Resources/uvChecker.png";
		// メッシュを追加
		particleQuadModel.meshes.push_back(quad);
	}

	// --- 頂点バッファの作成(メッシュごと) ---
	for (auto& mesh : particleQuadModel.meshes) {
		mesh.vertexResource = dxCommon->CreateBufferResource(sizeof(VertexData) * mesh.vertices.size());

		mesh.vertexBufferView.BufferLocation = mesh.vertexResource->GetGPUVirtualAddress();
		mesh.vertexBufferView.SizeInBytes = UINT(sizeof(VertexData) * mesh.vertices.size());
		mesh.vertexBufferView.StrideInBytes = sizeof(VertexData);

		VertexData* mappedData = nullptr;
		mesh.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedData));
		std::memcpy(mappedData, mesh.vertices.data(), sizeof(VertexData) * mesh.vertices.size());
		mesh.vertexResource->Unmap(0, nullptr);
	}
#pragma endregion


#pragma region 球
	// ==================================================== 
	// 球(Sphere)の頂点バッファ・インデックスバッファ
	// ====================================================
	const uint32_t kSubdivision = 16; // 球の分割数
	const uint32_t kSphereVertexCount = (kSubdivision + 1) * (kSubdivision + 1);
	const uint32_t kSphereIndexCount = kSubdivision * kSubdivision * 6;

	// --- 頂点バッファ ---
	Microsoft::WRL::ComPtr<ID3D12Resource> sphereVertexResource =
		dxCommon->CreateBufferResource(sizeof(VertexData) * kSphereVertexCount);

	D3D12_VERTEX_BUFFER_VIEW sphereVertexBufferView{};
	sphereVertexBufferView.BufferLocation = sphereVertexResource->GetGPUVirtualAddress();
	sphereVertexBufferView.SizeInBytes = UINT(sizeof(VertexData) * kSphereVertexCount);
	sphereVertexBufferView.StrideInBytes = sizeof(VertexData);
	
	// 頂点を計算して書き込む
	VertexData* sphereVertexData = nullptr;
	sphereVertexResource->Map(0, nullptr, reinterpret_cast<void**>(&sphereVertexData));
	Sphere sphere{ { 0.0f, 0.0f, 0.0f }, 1.0f }; // 中心と半径
	CreateSphereVertices(sphere, sphereVertexData, kSubdivision);
	sphereVertexResource->Unmap(0, nullptr);

	// --- インデックスバッファ ---
	Microsoft::WRL::ComPtr<ID3D12Resource> sphereIndexResource =
		dxCommon->CreateBufferResource(sizeof(uint32_t) * kSphereIndexCount);

	D3D12_INDEX_BUFFER_VIEW sphereIndexBufferView{};
	sphereIndexBufferView.BufferLocation = sphereIndexResource->GetGPUVirtualAddress();
	sphereIndexBufferView.SizeInBytes = UINT(sizeof(uint32_t) * kSphereIndexCount);
	sphereIndexBufferView.Format = DXGI_FORMAT_R32_UINT;

	// インデックスを計算して書き込む
	uint32_t* sphereIndexData = nullptr;
	sphereIndexResource->Map(0, nullptr, reinterpret_cast<void**>(&sphereIndexData));
	CreateSphereIndices(sphereIndexData, kSubdivision);
	sphereIndexResource->Unmap(0, nullptr);
#pragma endregion


#pragma region フィールド
	// ====================================================
	// フィールド(objから読み込む)
	// ====================================================
	ModelData terrainModel = LoadObjFile("resources/terrain", "terrain.obj");

	// --- 頂点バッファの作成(メッシュごと) ---
	for (auto& mesh : terrainModel.meshes) {
		mesh.vertexResource = dxCommon->CreateBufferResource(sizeof(VertexData) * mesh.vertices.size());

		mesh.vertexBufferView.BufferLocation = mesh.vertexResource->GetGPUVirtualAddress();
		mesh.vertexBufferView.SizeInBytes = UINT(sizeof(VertexData) * mesh.vertices.size());
		mesh.vertexBufferView.StrideInBytes = sizeof(VertexData);

		VertexData* mappedData = nullptr;
		mesh.vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedData));
		std::memcpy(mappedData, mesh.vertices.data(), sizeof(VertexData) * mesh.vertices.size());
		mesh.vertexResource->Unmap(0, nullptr);
	}
#pragma endregion
#pragma endregion


#pragma region 3Dモデル(マテリアル・行列)
#pragma region 球
	// ====================================================
	// 球(パーティクルの描画でもこのマテリアルを使う)
	// ====================================================
	// --- マテリアル ---
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResourceSphere =
		dxCommon->CreateBufferResource(sizeof(Material));

	Material* materialDataSphere = nullptr;
	materialResourceSphere->Map(0, nullptr, reinterpret_cast<void**>(&materialDataSphere));
	materialDataSphere->color = { 1.0f, 1.0f, 1.0f, 1.0f };               // RGBA
	materialDataSphere->lightingType = Lighting_HalfLambert;              // 3Dはライティング有効
	materialDataSphere->uvTransform = MyMath::Identity();                 // UV変換行列を初期化
	materialDataSphere->shininess = 50.0f;                                // 光沢度
	materialResourceSphere->Unmap(0, nullptr);

	// --- Transform と 座標変換行列 ---
	Transform sphereTransform = { { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } };

	Microsoft::WRL::ComPtr<ID3D12Resource> sphereWvpResource = dxCommon->CreateBufferResource(sizeof(TransformationMatrix));
	TransformationMatrix* sphereWvpData = nullptr;
	sphereWvpResource->Map(0, nullptr, reinterpret_cast<void**>(&sphereWvpData));
	sphereWvpData->WVP = MyMath::Identity();
	sphereWvpData->World = MyMath::Identity();
	sphereWvpData->WorldInverseTranspose = MyMath::Identity();
#pragma endregion


#pragma region フィールド
	// ====================================================
	// フィールド
	// ====================================================
	// --- マテリアル ---
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResourceTerrain =
		dxCommon->CreateBufferResource(sizeof(Material));

	Material* materialDataTerrain = nullptr;
	materialResourceTerrain->Map(0, nullptr, reinterpret_cast<void**>(&materialDataTerrain));
	materialDataTerrain->color = { 1.0f, 1.0f, 1.0f, 1.0f };              // RGBA
	materialDataTerrain->lightingType = Lighting_Lambert;                 // 3Dはライティング有効
	materialDataTerrain->uvTransform = MyMath::Identity();                // UV変換行列を初期化
	materialDataTerrain->shininess = 50.0f;                               // 光沢度
	materialResourceTerrain->Unmap(0, nullptr);

	// --- Transform と 座標変換行列 ---
	Transform terrainTransform = { { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } };

	Microsoft::WRL::ComPtr<ID3D12Resource> terrainWvpResource =
		dxCommon->CreateBufferResource(sizeof(TransformationMatrix));
	TransformationMatrix* terrainWvpData = nullptr;
	terrainWvpResource->Map(0, nullptr, reinterpret_cast<void**>(&terrainWvpData));
	terrainWvpData->WVP = MyMath::Identity();
	terrainWvpData->World = MyMath::Identity();
	terrainWvpData->WorldInverseTranspose = MyMath::Identity();
#pragma endregion
#pragma endregion


#pragma region ライト・カメラ
#pragma region 平行光源
	// ====================================================
	// 平行光源
	// ====================================================
	Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource =
		dxCommon->CreateBufferResource(sizeof(DirectionalLight));
	DirectionalLight* directionalLightData = nullptr;
	directionalLightResource->Map(0, nullptr, reinterpret_cast<void**>(&directionalLightData));
	// 初期値設定 
	directionalLightData->color = { 1.0f,1.0f,1.0f,1.0f };
	directionalLightData->direction = MyMath::Normalize({ 0.0f, -1.0f, 0.0f });
	directionalLightData->intensity = 1.0f;
#pragma endregion


#pragma region 点光源
	// ====================================================
	// 点光源
	// ====================================================
	Microsoft::WRL::ComPtr<ID3D12Resource> pointLightResource =
		dxCommon->CreateBufferResource(sizeof(PointLight));
	PointLight* pointLightData = nullptr;
	pointLightResource->Map(0, nullptr, reinterpret_cast<void**>(&pointLightData));

	// 初期値設定 
	pointLightData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	pointLightData->position = { 0.0f, 2.0f, 0.0f };
	pointLightData->intensity = 1.0f;
	pointLightData->radius = 10.0f;
	pointLightData->decay = 2.0f;
#pragma endregion


#pragma region スポットライト
	// ====================================================
	// スポットライト
	// ====================================================
	Microsoft::WRL::ComPtr<ID3D12Resource> spotLightResource =
		dxCommon->CreateBufferResource(sizeof(SpotLight));
	SpotLight* spotLightData = nullptr;
	spotLightResource->Map(0, nullptr, reinterpret_cast<void**>(&spotLightData));

	// 初期値設定
	spotLightData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	spotLightData->position = { 2.0f, 1.25f, 0.0f };
	spotLightData->distance = 7.0f;
	spotLightData->direction = MyMath::Normalize({ -1.0f, -1.0f, 0.0f });
	spotLightData->intensity = 4.0f;
	spotLightData->decay = 2.0f;
	spotLightData->cosAngle = std::cos(static_cast<float>(M_PI) / 3.0f);
	spotLightData->cosFalloffStart = std::cos(static_cast<float>(M_PI) / 6.0f);
	
	// 角度の初期値
	static float spotAngle = static_cast<float>(M_PI) / 3.0f;
	static float falloffStartAngle = static_cast<float>(M_PI) / 6.0f;
	spotLightData->cosAngle = std::cos(spotAngle);
	spotLightData->cosFalloffStart = std::cos(falloffStartAngle);
#pragma endregion


#pragma region カメラ
	// ====================================================
	// カメラ(シェーダーに渡すカメラ位置)
	// ====================================================
	Microsoft::WRL::ComPtr<ID3D12Resource> cameraResource =
		dxCommon->CreateBufferResource(sizeof(CameraForGPU));
	CameraForGPU* cameraData = nullptr;
	cameraResource->Map(0, nullptr, reinterpret_cast<void**>(&cameraData));
	cameraData->worldPosition = cameraTransform.translate; // 初期値 

	// --- サウンド再生 ---
	// SoundPlayWave(xAudio2.Get(), soundData1); // 音声データ解放
#pragma endregion
#pragma endregion

#pragma region テクスチャ
	// ====================================================
	// DescriptorSize の取得
	// ====================================================
	const uint32_t descriptorSizeSRV = dxCommon->GetDescriptorSizeSRV();
	const uint32_t descriptorSizeRTV = dxCommon->GetDescriptorSizeRTV();
	const uint32_t descriptorSizeDSV = dxCommon->GetDescriptorSizeDSV();

#pragma region 1枚目(パーティクル用 uvChecker) 
	// ====================================================
	// 1枚目:パーティクル用(uvChecker)→ SRV 1番
	// ====================================================
	// --- 読み込みと転送 ---
	DirectX::ScratchImage mipImages = DirectXCommon::LoadTexture(particleQuadModel.meshes[0].material.textureFilePath);
	const DirectX::TexMetadata& metadata = mipImages.GetMetadata();
	Microsoft::WRL::ComPtr<ID3D12Resource> textureResource =
		dxCommon->CreateTextureResource(metadata);
	ID3D12Resource* intermediateResource = dxCommon->UploadTextureData(textureResource.Get(), mipImages);

	// ----- SRVの設定 -----
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = metadata.format;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = UINT(metadata.mipLevels);

	D3D12_CPU_DESCRIPTOR_HANDLE textureSrvHandleCPU = dxCommon->GetSRVCPUDescriptorHandle(1);
	D3D12_GPU_DESCRIPTOR_HANDLE textureSrvHandleGPU = dxCommon->GetSRVGPUDescriptorHandle(1);

	dxCommon->GetDevice()->CreateShaderResourceView(textureResource.Get(), &srvDesc, textureSrvHandleCPU);
#pragma endregion


#pragma region 2枚目(モンスターボール)
	// ====================================================
	// 2枚目:モンスターボール → SRV 2番
	// ==================================================== D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc2{};
	// --- 読み込みと転送 ---
	DirectX::ScratchImage mipImages2 = DirectXCommon::LoadTexture("Resources/monsterBall.png");
	const DirectX::TexMetadata& metadata2 = mipImages2.GetMetadata();
	Microsoft::WRL::ComPtr<ID3D12Resource> textureResource2 =
		dxCommon->CreateTextureResource(metadata2);
	ID3D12Resource* intermediateResource2 = dxCommon->UploadTextureData(textureResource2.Get(), mipImages2);
	// --- SRVの作成 ---
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc2{};
	srvDesc2.Format = metadata2.format;
	srvDesc2.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc2.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc2.Texture2D.MipLevels = UINT(metadata2.mipLevels);

	D3D12_CPU_DESCRIPTOR_HANDLE textureSrvHandleCPU2 = dxCommon->GetSRVCPUDescriptorHandle(2);
	D3D12_GPU_DESCRIPTOR_HANDLE textureSrvHandleGPU2 = dxCommon->GetSRVGPUDescriptorHandle(2);

	// SRVを生成 
	device->CreateShaderResourceView(textureResource2.Get(), &srvDesc2, textureSrvHandleCPU2);
#pragma endregion


#pragma region 3枚目(フィールド用 grass)
	// ====================================================
	// 3枚目:フィールド用(grass)→ SRV 4番
	// ====================================================
	// --- 読み込みと転送 --- 
	DirectX::ScratchImage mipImages3 = DirectXCommon::LoadTexture(terrainModel.meshes[0].material.textureFilePath);
	const DirectX::TexMetadata& metadata3 = mipImages3.GetMetadata();
	Microsoft::WRL::ComPtr<ID3D12Resource> textureResource3 =
		dxCommon->CreateTextureResource(metadata3);
	ID3D12Resource* intermediateResource3 = dxCommon->UploadTextureData(textureResource3.Get(), mipImages3);
	// --- SRVの作成 ---
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc3{};
	srvDesc3.Format = metadata3.format;
	srvDesc3.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc3.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc3.Texture2D.MipLevels = UINT(metadata3.mipLevels);

	D3D12_CPU_DESCRIPTOR_HANDLE textureSrvHandleCPU3 = dxCommon->GetSRVCPUDescriptorHandle(4);
	D3D12_GPU_DESCRIPTOR_HANDLE textureSrvHandleGPU3 = dxCommon->GetSRVGPUDescriptorHandle(4);
	device->CreateShaderResourceView(textureResource3.Get(), &srvDesc3, textureSrvHandleCPU3);
#pragma endregion

	// テクスチャ切り替え用フラグ(true:モンスターボール / false:uvChecker)
	bool useMonsterBall = true;
#pragma endregion


#pragma region パーティクル
#pragma region インスタンシング用リソース
	// ====================================================
	// インスタンシング用リソース → SRV 3番
	// ====================================================
	const uint32_t kNumMaxInstances = 10; // 最大インスタンス数

	// TransformationMatrix を kNumInstances 個分格納できる
	Microsoft::WRL::ComPtr<ID3D12Resource> instancingResource =
		dxCommon->CreateBufferResource(sizeof(ParticleForGPU) * kNumMaxInstances); // ParticleForGPU は GPU側で使う構造体

	// 初期値(単位行列・白)を書き込む
	ParticleForGPU* instancingData = nullptr;
	instancingResource->Map(0, nullptr, reinterpret_cast<void**>(&instancingData));
	for (uint32_t index = 0; index < kNumMaxInstances; ++index) {
		instancingData[index].WVP = MyMath::Identity();
		instancingData[index].World = MyMath::Identity();
		instancingData[index].color = { 1.0f, 1.0f, 1.0f, 1.0f };
	}

	// StructuredBuffer 用の SRV (SRVヒープの index 3)  
	D3D12_SHADER_RESOURCE_VIEW_DESC instancingSrvDesc{};
	instancingSrvDesc.Format = DXGI_FORMAT_UNKNOWN;
	instancingSrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	instancingSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	instancingSrvDesc.Buffer.FirstElement = 0;
	instancingSrvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;
	instancingSrvDesc.Buffer.NumElements = kNumMaxInstances;
	instancingSrvDesc.Buffer.StructureByteStride = sizeof(ParticleForGPU);

	D3D12_CPU_DESCRIPTOR_HANDLE instancingSrvHandleCPU = dxCommon->GetSRVCPUDescriptorHandle(3);
	D3D12_GPU_DESCRIPTOR_HANDLE instancingSrvHandleGPU = dxCommon->GetSRVGPUDescriptorHandle(3);
	device->CreateShaderResourceView(instancingResource.Get(), &instancingSrvDesc, instancingSrvHandleCPU);
#pragma endregion


#pragma region 乱数・時間
	// ====================================================
	// 乱数
	// ====================================================  
	std::random_device seedGenerator;
	std::mt19937 randomEngine(seedGenerator());
	// 一様分布生成器（-1.0f ～ 1.0f）
	std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);

	// 1フレームの時間(60fps固定)
	const float kDeltaTime = 1.0f / 60.0f; // 60fps固定  
#pragma endregion

#pragma region エミッター・加速度フィールド
	// ====================================================
	// エミッター(パーティクルの発生装置)
	// ====================================================
	//Particle particles[kNumMaxInstances];
	//for (uint32_t index = 0; index < kNumMaxInstances; ++index) {
	//	particles[index] = MakeNewParticle(randomEngine);
	//}

	Emitter emitter{};             // Emitter構造体の初期化
	emitter.count = 3;             // 1フレームで生成するパーティクルの数 
	emitter.frequency = 0.5f;      // 0.5秒ごとに発生 
	emitter.frequencyTime = 0.0f;  // 頻度用の時刻。0で初期化  
	emitter.transform.translate = { 0.0f, 0.0f, 0.0f };
	emitter.transform.rotate = { 0.0f, 0.0f, 0.0f };
	emitter.transform.scale = { 1.0f, 1.0f, 1.0f };

	// ====================================================
	// 加速度フィールド(範囲に入ったパーティクルを加速させる)
	// ====================================================
	AccelerationField accelerationField;
	accelerationField.acceleration = { 15.0f, 0.0f, 0.0f }; // X方向に加速する
	accelerationField.area.min = { -1.0f, -1.0f, -1.0f };   // 範囲の最小
	accelerationField.area.max = { 1.0f,  1.0f,  1.0f };    // 範囲の最大
#pragma endregion


#pragma region パーティクルのリスト
	// ====================================================
	// パーティクルのリスト(最初の分を作っておく)
	// ====================================================
	std::list<Particle> particles;
	for (uint32_t index = 0; index < kNumMaxInstances; ++index) {
		particles.push_back(MakeNewParticle(randomEngine, emitter.transform.translate));
	}
#pragma endregion
#pragma endregion


#pragma region GPUへの転送を実行
	// ====================================================
	// ここまで積んだコマンド(テクスチャ転送など)をGPUで実行する
	// ====================================================
	// --- コマンドリストを閉じる ---
	hr = commandList->Close();
	assert(SUCCEEDED(hr));

	// --- GPUに実行させる ---
	ID3D12CommandList* commandLists[] = { commandList };
	dxCommon->GetCommandQueue()->ExecuteCommandLists(1, commandLists);

	// --- 実行が終わるまで待つ ---
	static uint64_t initFenceValue = 0;
	initFenceValue++;
	dxCommon->GetCommandQueue()->Signal(dxCommon->GetFence(), initFenceValue);
	if (dxCommon->GetFence()->GetCompletedValue() < initFenceValue) {
		dxCommon->GetFence()->SetEventOnCompletion(initFenceValue, dxCommon->GetFenceEvent());
		WaitForSingleObject(dxCommon->GetFenceEvent(), INFINITE);
	}


	// メインループで使えるようにコマンドリストとアロケータをリセットする
	hr = dxCommon->GetCommandAllocator()->Reset();
	assert(SUCCEEDED(hr));
	hr = commandList->Reset(dxCommon->GetCommandAllocator(), nullptr);
	assert(SUCCEEDED(hr));

	// --- 転送用の一時バッファを解放する ---
	intermediateResource->Release();
	intermediateResource2->Release();
	intermediateResource3->Release();
	TextureManager::GetInstance()->ReleaseIntermediateResources();
#pragma endregion
#pragma endregion


#pragma region 最初のシーンの初期化
	// ====================================================
	// 起動時のログ出力
	// ==================================================== 
	// ----- 初期状態のログ出力 -----
	Logger::Log("Hello, DirectX!\n");
	Logger::Log(std::format("Window Size : {} x {}\n", WinApp::kClientWidth, WinApp::kClientHeight));
	// ワイド文字列の変換テスト
	std::wstring wstr = L"WideStringTest";
	Logger::Log(StringUtility::ConvertString(std::format(L"WSTRING:{}\n", wstr)));
	
	// ====================================================
	// 3Dモデルの読み込み
	// ====================================================
	ModelManager::GetInstance()->LoadModel("plane.obj");
	ModelManager::GetInstance()->LoadModel("teapot.obj");

	// ====================================================
	// 3Dオブジェクトの初期化
	// ====================================================
	// 一つ目
	object3d = new Object3d();
	object3d->Initialize(object3dCommon);
	object3d->SetModel("plane.obj");

	// 2つ目
	object3d2 = new Object3d();
	object3d2->Initialize(object3dCommon);
	object3d2->SetModel("teapot.obj");
	object3d2->SetTranslate({ 3.0f, 0.0f, 0.0f });

	// ====================================================
	// スプライトの初期化(5枚を横に並べる)
	// ====================================================
	std::vector<Sprite*> sprites;
	for (uint32_t i = 0; i < 5; ++i) {
		Sprite* sprite = new Sprite();
		std::string textureFilePath = (i % 2 == 0) ? "Resources/uvChecker.png" : "Resources/monsterBall.png";
		sprite->Initialize(spriteCommon, textureFilePath);
		sprite->SetPosition({ 200.0f * i, 0.0f });
		// sprite->SetSize({ 150.0f, 150.0f });
		sprites.push_back(sprite);
	}
#pragma endregion

	// ====================================================
	// メインループ
	// ====================================================
	while (true) {
#pragma region フレームの開始
		// Windowsのメッセージ処理
		if (winApp->ProcessMessage()) {
			// ゲームループを抜ける
			break;
		}
		
		// --- 入力の更新 ---
		input->Update();

		// 入力のテスト(0キーを押した瞬間にデバッグ出力)
		if (input->TriggerKey(DIK_0))
		{
			OutputDebugStringA("Hit 0\n");
		}
#pragma endregion

#pragma region ImGui
#ifdef USE_IMGUI
		// ====================================================
		// ImGui のフレーム開始(毎フレーム最初に呼ぶ)
		// ====================================================
		imGuiManager->Begin();

#pragma region キー入力の確認
		// ====================================================
		// ウィンドウ「Input Test」:キー入力の確認
		// ====================================================
		ImGui::Begin("キー入力の確認");
		// PushKey（押しっぱなし判定）の確認
		if (input->PushKey(DIK_0)) {
			ImGui::Text("Key 0 (Push): PUSHED!");
		}
		else {
			ImGui::Text("Key 0 (Push): OFF");
		}

		// --- TriggerKey(押した瞬間)の確認:押した回数を数える ---
		static int hitCount = 0;
		if (input->TriggerKey(DIK_0)) {
			hitCount++; // 押された瞬間だけ +1 される
		}
		ImGui::Text("Key 0 (Trigger Count): %d", hitCount);

		ImGui::End();
#pragma endregion


#pragma region ライト・カメラ
		// ====================================================
		// ライトとカメラ
		// ====================================================
		// ----------------------------------------------------
		// 平行光源
		// ----------------------------------------------------
		ImGui::SeparatorText("ライト");
		// ライトの色
		static float lightColor[4] = {
			directionalLightData->color.x,
			directionalLightData->color.y,
			directionalLightData->color.z,
			directionalLightData->color.w
		};
		if (ImGui::ColorEdit4("ライトの色", lightColor)) {
			directionalLightData->color.x = lightColor[0];
			directionalLightData->color.y = lightColor[1];
			directionalLightData->color.z = lightColor[2];
			directionalLightData->color.w = lightColor[3];
		}

		// ライトの向き  
		if (ImGui::SliderFloat3("ライトの向き", &directionalLightData->direction.x, -1.0f, 1.0f)) {
			Vector3& d = directionalLightData->direction;
			float lengthSq = d.x * d.x + d.y * d.y + d.z * d.z;
			if (lengthSq > 0.0001f) {
				d = MyMath::Normalize(d);
			}
			else {
				d = { 0.0f, -1.0f, 0.0f }; // 0のときは初期の向きに戻す 
			}
		}

		// ----------------------------------------------------
		// 点光源
		// ----------------------------------------------------
		ImGui::ColorEdit4("点光源の色", &pointLightData->color.x);
		ImGui::DragFloat3("点光源の位置", &pointLightData->position.x, 0.1f);
		ImGui::SliderFloat("点光源の強度", &pointLightData->intensity, 0.0f, 5.0f);

		// ----------------------------------------------------
		// スポットライト
		// ----------------------------------------------------
		ImGui::ColorEdit4("スポットライトの色", &spotLightData->color.x);
		ImGui::DragFloat3("スポットライトの位置", &spotLightData->position.x, 0.1f);
		ImGui::SliderFloat("スポットライトの強度", &spotLightData->intensity, 0.0f, 5.0f);
		// 角度調整用スライダー
		bool angleChanged = false;
		angleChanged |= ImGui::SliderAngle("スポットライトの角度", &spotAngle, 0.0f, 89.0f);
		angleChanged |= ImGui::SliderAngle("SpotLight 減衰", &falloffStartAngle, 0.0f, 89.0f);
		// 角度の制限
		if (falloffStartAngle >= spotAngle) {
			falloffStartAngle = spotAngle - 0.001f;
		}
		// cos値を計算してGPU用データに書き込む
		if (angleChanged) {
			spotLightData->cosAngle = std::cos(spotAngle);
			spotLightData->cosFalloffStart = std::cos(falloffStartAngle);
		}

		// ----------------------------------------------------
		// 平行光源の明るさ
		// ----------------------------------------------------
		ImGui::SliderFloat("平行光源の強度", &directionalLightData->intensity, 0.0f, 5.0f);

		// ----------------------------------------------------
		// カメラ
		// ----------------------------------------------------
		ImGui::SeparatorText("カメラ");
		// デバッグカメラに切り替えるか
		ImGui::Checkbox("デバッグカメラに切り替える", &useDebugCamera);
		// 通常カメラの位置と回転
		ImGui::SliderFloat3("カメラのトランスフォーム", &cameraTransform.translate.x, -20.0f, 20.0f);
		ImGui::SliderAngle("X軸回転", &cameraTransform.rotate.x);
		ImGui::SliderAngle("Y軸回転", &cameraTransform.rotate.y);
		ImGui::SliderAngle("Z軸回転", &cameraTransform.rotate.z);
#pragma endregion


#pragma region 球・パーティクル
		// =====================================
		// 球とパーティクルの設定
		// ===================================== 
		ImGui::Begin("球とパーティクル");
		// ----------------------------------------------------
		// 球の Transform
		// ----------------------------------------------------
		ImGui::SeparatorText("球のトランスフォーム");
		ImGui::DragFloat3("球の位置", &sphereTransform.translate.x, 0.1f);
		ImGui::SliderAngle("X軸回転", &sphereTransform.rotate.x);
		ImGui::SliderAngle("Y軸回転", &sphereTransform.rotate.y);
		ImGui::SliderAngle("Z軸回転", &sphereTransform.rotate.z);
		ImGui::DragFloat3("サイズ", &sphereTransform.scale.x, 0.1f, 0.01f, 10.0f);
		
		// ----------------------------------------------------
		// エミッターの位置
		// ----------------------------------------------------
		ImGui::DragFloat3("エミッターの位置", &emitter.transform.translate.x, 0.01f, -100.0f, 100.0f);

		// ----------------------------------------------------
		// パーティクルの操作ボタン
		// ----------------------------------------------------
		// Particleをリスタート 
		//if (ImGui::Button("Restart Particles")) {
		//	for (uint32_t index = 0; index < kNumMaxInstances; ++index) {
		//		particles[index] = MakeNewParticle(randomEngine);
		//	}
		//}
		// --- リスタート:全部消して作り直す ---
		if (ImGui::Button("リスタート")) {
			particles.clear();
			for (uint32_t index = 0; index < kNumMaxInstances; ++index) {
				particles.push_back(MakeNewParticle(randomEngine, emitter.transform.translate));
			}
		}
		// --- 追加 ---
		if (ImGui::Button("追加")) {
			particles.splice(particles.end(), Emit(emitter, randomEngine));
		}

		// ----------------------------------------------------
		// パーティクルの設定
		// ----------------------------------------------------
		ImGui::Checkbox("ビルボードの有効", &useBillboard);
		ImGui::Checkbox("アップデート", &isUpdate);
		ImGui::SliderAngle("Z軸回転", &particleRotateZ);
		ImGui::Checkbox("加速フィールド", &useAccelerationField);

		// ----------------------------------------------------
		// FPS表示
		// ----------------------------------------------------
		ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);

		// ----------------------------------------------------
		// 球の色(パーティクルも同じマテリアルを使う)
		// ----------------------------------------------------
		static float fenceColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
		if (ImGui::ColorEdit4("球の色", fenceColor)) {
			materialDataSphere->color.x = fenceColor[0];
			materialDataSphere->color.y = fenceColor[1];
			materialDataSphere->color.z = fenceColor[2];
			materialDataSphere->color.w = fenceColor[3];
		}
		ImGui::End();
#pragma endregion

#pragma region スプライト
		// ====================================================
		// スプライト1枚ずつの設定
		// ====================================================
		ImGui::Begin("スプライト");
		for (uint32_t i = 0; i < sprites.size(); ++i) {
			ImGui::PushID(i);
			if (ImGui::TreeNode("Sprite", "Sprite %u", i)) {
				// --- 位置 ---
				Vector2 spritePosition = sprites[i]->GetPosition();
				if (ImGui::DragFloat2("位置", &spritePosition.x, 1.0f)) {
					sprites[i]->SetPosition(spritePosition);
				}
				// --- 回転 ---
				float spriteRotation = sprites[i]->GetRotation();
				if (ImGui::SliderAngle("回転", &spriteRotation)) {
					sprites[i]->SetRotation(spriteRotation);
				}
				// --- 色 ---
				Vector4 spriteColor = sprites[i]->GetColor();
				if (ImGui::ColorEdit4("色", &spriteColor.x)) {
					sprites[i]->SetColor(spriteColor);
				}
				// --- サイズ ---
				Vector2 spriteSize = sprites[i]->GetSize();
				if (ImGui::DragFloat2("サイズ", &spriteSize.x, 1.0f)) {
					sprites[i]->SetSize(spriteSize);
				}
				ImGui::TreePop();
				// --- アンカーポイント ---
				Vector2 anchorPoint = sprites[i]->GetAnchorPoint();
				if (ImGui::SliderFloat2("アンカーポイント", &anchorPoint.x, -1.0f, 2.0f)) {
					sprites[i]->SetAnchorPoint(anchorPoint);
				}
				// --- 左右反転 ---
				bool isFlipX = sprites[i]->GetIsFlipX();
				if (ImGui::Checkbox("左右反転", &isFlipX)) {
					sprites[i]->SetIsFlipX(isFlipX);
				}
				// --- 上下反転 ---
				bool isFlipY = sprites[i]->GetIsFlipY();
				if (ImGui::Checkbox("上下反転", &isFlipY)) {
					sprites[i]->SetIsFlipY(isFlipY);
				}
				// --- テクスチャの切り出し位置(左上) ---
				Vector2 textureLeftTop = sprites[i]->GetTextureLeftTop();
				if (ImGui::DragFloat2("TextureLeftTop", &textureLeftTop.x, 1.0f)) {
					sprites[i]->SetTextureLeftTop(textureLeftTop);
				}
				// --- テクスチャの切り出しサイズ ---
				Vector2 textureSize = sprites[i]->GetTextureSize();
				if (ImGui::DragFloat2("TextureSize", &textureSize.x, 1.0f)) {
					sprites[i]->SetTextureSize(textureSize);
				}
			}
			ImGui::PopID();
		}
		ImGui::End();
#pragma endregion

		// ====================================================
		// ImGui のデモウィンドウ(使い方の見本)
		// ====================================================
		ImGui::ShowDemoWindow();
#endif
#pragma endregion


#pragma region 更新処理
		// ====================================================
		// カメラ(ビュー行列・プロジェクション行列)
		// ====================================================
		Matrix4x4 worldMatrix = MyMath::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate);
		// --- デバッグカメラの更新 ---
		debugCamera.Update();
		// --- ビュー行列(デバッグカメラ / 通常カメラを切り替え) ---
		Matrix4x4 viewMatrix;
		if (useDebugCamera) {
			// デバッグカメラのビュー行列 
			viewMatrix = debugCamera.GetViewMatrix();
		}
		else {
			// 通常のゲームカメラのビュー行列 
			Matrix4x4 cameraMatrix = MyMath::MakeAffineMatrix(cameraTransform.scale, cameraTransform.rotate, cameraTransform.translate);
			viewMatrix = MyMath::Inverse(cameraMatrix);
		}

		// --- プロジェクション行列(遠近感) ---
		Matrix4x4 projectionMatrix = MyMath::MakePerspectiveFovMatrix(0.45f, float(WinApp::kClientWidth) / float(WinApp::kClientHeight), 0.1f, 100.0f);

		// --- カメラの位置をシェーダー用に書き込む(ビュー行列の逆 = カメラのワールド行列) ---
		Matrix4x4 cameraWorldMatrix = MyMath::Inverse(viewMatrix);
		cameraData->worldPosition = {
			cameraWorldMatrix.m[3][0],
			cameraWorldMatrix.m[3][1],
			cameraWorldMatrix.m[3][2]
		};

		// ====================================================
		// 球の行列
		// ====================================================
		// Fenceの行列更新 
		Matrix4x4 sphereWorldMatrix  = MyMath::MakeAffineMatrix(sphereTransform.scale, sphereTransform.rotate, sphereTransform.translate);
		Matrix4x4 fenceWvpMatrix = MyMath::Multiply(sphereWorldMatrix , MyMath::Multiply(viewMatrix, projectionMatrix));
		sphereWvpData->World = sphereWorldMatrix ;
		sphereWvpData->WVP = fenceWvpMatrix;
		sphereWvpData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(sphereWorldMatrix ));

		// ====================================================
		// フィールドの行列
		// ====================================================
		Matrix4x4 terrainWorldMatrix = MyMath::MakeAffineMatrix(terrainTransform.scale, terrainTransform.rotate, terrainTransform.translate);
		Matrix4x4 terrainWvpMatrix = MyMath::Multiply(terrainWorldMatrix, MyMath::Multiply(viewMatrix, projectionMatrix));
		terrainWvpData->World = terrainWorldMatrix;
		terrainWvpData->WVP = terrainWvpMatrix;
		terrainWvpData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(terrainWorldMatrix));

#pragma region パーティクルの更新
		// ====================================================
		// ビルボード行列(カメラの回転だけを取り出す)
		// ====================================================
		Matrix4x4 billboardMatrix = MyMath::Identity();
		if (useBillboard) {
			billboardMatrix = MyMath::Inverse(viewMatrix); // = カメラ行列
			billboardMatrix.m[3][0] = 0.0f;                // 平行移動成分はいらない
			billboardMatrix.m[3][1] = 0.0f;
			billboardMatrix.m[3][2] = 0.0f;
		}

		// ====================================================
		// エミッター:時間がたつと自動でパーティクルを発生させる
		// ====================================================
		if (isUpdate) {
			emitter.frequencyTime += kDeltaTime;                                 // 時刻を進める 
			if (emitter.frequency <= emitter.frequencyTime) {                    // 頻度より大きければ発生
				particles.splice(particles.end(), Emit(emitter, randomEngine));
				emitter.frequencyTime -= emitter.frequency;                      // 余計に過ぎた時間も加味して頻度計算する
			}
		}

		// ====================================================
		// パーティクル1つずつの更新と、インスタンシング用データへの書き込み
		// ====================================================
		uint32_t numInstance = 0; // 今回描画する数
		for (std::list<Particle>::iterator particleIterator = particles.begin();
			particleIterator != particles.end(); ) {

			// --- 寿命が来たら、リストから消す(戻り値が次のイテレータ) ---
			if ((*particleIterator).lifeTime <= (*particleIterator).currentTime) {
				particleIterator = particles.erase(particleIterator);
				continue;
			}

			// --- 加速度フィールドの範囲内なら加速させる ---
			if (useAccelerationField) { // フィールドON/OFF
				if (IsCollision(accelerationField.area, (*particleIterator).transform.translate)) {
					(*particleIterator).velocity.x += accelerationField.acceleration.x * kDeltaTime;
					(*particleIterator).velocity.y += accelerationField.acceleration.y * kDeltaTime;
					(*particleIterator).velocity.z += accelerationField.acceleration.z * kDeltaTime;
				}
			}

			// --- 位置と経過時間を進める ---
			if (isUpdate) {
				(*particleIterator).transform.translate.x += (*particleIterator).velocity.x * kDeltaTime;
				(*particleIterator).transform.translate.y += (*particleIterator).velocity.y * kDeltaTime;
				(*particleIterator).transform.translate.z += (*particleIterator).velocity.z * kDeltaTime;
				(*particleIterator).currentTime += kDeltaTime;
			}

			// --- 描画用データを書き込む(最大数まで) ---
			if (numInstance < kNumMaxInstances) {
				Matrix4x4 scaleMatrix = MyMath::MakeAffineMatrix(
					(*particleIterator).transform.scale, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f });
				Matrix4x4 translateMatrix = MyMath::MakeAffineMatrix(
					{ 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, (*particleIterator).transform.translate);
				Matrix4x4 worldMatrix = MyMath::Multiply(scaleMatrix, MyMath::Multiply(billboardMatrix, translateMatrix));
				Matrix4x4 worldViewProjectionMatrix =
					MyMath::Multiply(worldMatrix, MyMath::Multiply(viewMatrix, projectionMatrix));

				instancingData[numInstance].WVP = worldViewProjectionMatrix;
				instancingData[numInstance].World = worldMatrix;
				instancingData[numInstance].color = (*particleIterator).color;

				float alpha = 1.0f - ((*particleIterator).currentTime / (*particleIterator).lifeTime);
				instancingData[numInstance].color.w = alpha;

				++numInstance;
			}
			++particleIterator; // ifの外
		}
#pragma endregion

		// ====================================================
		// スプライトの更新
		// ====================================================
		for (Sprite* sprite : sprites) {
			sprite->Update();
		}

		// ====================================================
		// 3Dオブジェクトの更新
		// ====================================================
		object3d->Update();
		object3d2->Update();
#pragma endregion

		imGuiManager->End();

#pragma region 描画処理
		// =====================================
		// 描画前処理
		// ===================================== 
		dxCommon->PreDraw();
		srvManager->PreDraw();

#pragma region 3Dオブジェクトの描画
		// ====================================================
		// 3Dオブジェクトの描画
		// ====================================================
		object3dCommon->PreDraw();

		// ライト・カメラ
		commandList->SetGraphicsRootConstantBufferView(4, cameraResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(5, pointLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(6, spotLightResource->GetGPUVirtualAddress());

		// 描画
		object3d->Draw();
		object3d2->Draw();
#pragma endregion

		// =================================
		// 球の描画(Object3d用パイプライン) 
		// ================================= 
		/*
		commandList->SetGraphicsRootSignature(rootSignature.Get());
		commandList->SetPipelineState(graphicsPipelineStates[kBlendModeNone].Get());
		commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		commandList->IASetVertexBuffers(0, 1, &sphereVertexBufferView);
		commandList->IASetIndexBuffer(&sphereIndexBufferView);

		commandList->SetGraphicsRootConstantBufferView(0, sphereWvpResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(1, materialResourceSphere->GetGPUVirtualAddress());
		commandList->SetGraphicsRootDescriptorTable(2, textureSrvHandleGPU2);
		commandList->SetGraphicsRootConstantBufferView(3, directionalLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(4, cameraResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(5, pointLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(6, spotLightResource->GetGPUVirtualAddress());

		commandList->DrawIndexedInstanced(kSphereIndexCount, 1, 0, 0, 0);


		// =================================
		// フィールドの描画
		// =================================
		commandList->SetGraphicsRootConstantBufferView(0, terrainWvpResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(1, materialResourceTerrain->GetGPUVirtualAddress());
		commandList->SetGraphicsRootDescriptorTable(2, textureSrvHandleGPU3);

		for (const auto& mesh : terrainModel.meshes) {
			commandList->IASetVertexBuffers(0, 1, &mesh.vertexBufferView);
			commandList->DrawInstanced(static_cast<UINT>(mesh.vertices.size()), 1, 0, 0);
		}

		// 共通設定
		commandList->SetGraphicsRootSignature(particleRootSignature.Get());
		commandList->SetPipelineState(particlePipelineState.Get());

		// =================================
		// 3D描画
		// =================================
		// トポロジ
		commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		// [0] Instancing用 StructuredBuffer (VS / t0)
		commandList->SetGraphicsRootDescriptorTable(0, instancingSrvHandleGPU);
		// [1] Material (PS / b0)
		commandList->SetGraphicsRootConstantBufferView(1, materialResourceSphere->GetGPUVirtualAddress());
		// [2] Texture (PS / t0)
		commandList->SetGraphicsRootDescriptorTable(2, textureSrvHandleGPU);

		// 描画：6頂点の板ポリゴンを kNumInstances 回
		for (const auto& mesh : particleQuadModel.meshes) {
			commandList->IASetVertexBuffers(0, 1, &mesh.vertexBufferView);
			commandList->DrawInstanced(static_cast<UINT>(mesh.vertices.size()), numInstance, 0, 0);
		}
		*/


#pragma region スプライトの描画
		// ====================================================
		// スプライトの描画
		// ====================================================
		// Spriteの描画準備
		spriteCommon->PreDraw();

		// ライト・カメラの CBuffer をセット
		commandList->SetGraphicsRootConstantBufferView(3, directionalLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(4, cameraResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(5, pointLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(6, spotLightResource->GetGPUVirtualAddress());

		// 描画
		for (Sprite* sprite : sprites) {
			sprite->Draw();
		}
#pragma endregion


#pragma region ImGuiの描画
#ifdef USE_IMGUI
		// ====================================================
		// ImGuiの描画
		// ====================================================
		imGuiManager->Draw();
#endif
#pragma endregion

		// ====================================================
		// 描画後処理
		// ====================================================
		dxCommon->PostDraw();
#pragma endregion

		// ====================================================
		// 前フレームのキー状態を保存
		// ====================================================
		std::memcpy(keyPre, key, sizeof(key));

	}


#pragma region 解放処理
	// ====================================================
	// 音声
	// ====================================================
	xAudio2.Reset();              // XAudio2インスタンス解放  
	//SoundUnload(&soundData1);     // 音声データ解放

	// ====================================================
	// スプライト
	// ====================================================
	for (Sprite* sprite : sprites) {
		delete sprite;
	}
	delete spriteCommon;

	// ====================================================
	// 3Dオブジェクト・3Dモデル
	// ====================================================
	delete object3d;
	delete object3d2;
	delete object3dCommon;
	ModelManager::GetInstance()->Finalize();

	// ====================================================
	// テクスチャ
	// ====================================================
	TextureManager::GetInstance()->Finalize();

	// ====================================================
	// ImGuiマネージャー
	// ====================================================
	imGuiManager->Finalize();
	delete imGuiManager;

	// ====================================================
	// SRVマネージャー
	// ====================================================
	delete srvManager;

	// ====================================================
	// 基盤
	// ====================================================
	delete input;          // 入力
	delete dxCommon;       // DirectX
	winApp->Finalize();    // WindowsAPIの終了処理
	delete winApp;         // WindowsAPI

	CoUninitialize();
#pragma endregion

	return 0;
};