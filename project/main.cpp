// ===== 標準ライブラリ =====
#define _USE_MATH_DEFINES       // M_PI などの数学定数を使う
#include <cmath>                // 数学関数(sin, cos など)
#include <cstdint>              // int32_t などの整数型
#include <cassert>              // assert
#include <cstring>              // memcpy, strncmp
#include <string>               // 文字列
#include <format>               // 文字列の書式指定
#include <filesystem>           // フォルダ・ファイル操作
#include <fstream>              // ファイル読み書き
#include <chrono>               // 時間
#include <vector>               // 可変長配列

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

// ===== エンジン =====
#include "base/WinApp.h"                // ウィンドウ
#include "base/DirectXCommon.h"         // DirectX基盤
#include "base/TextureManager.h"        // テクスチャ管理
#include "base/Logger.h"                // ログ出力
#include "base/StringUtility.h"         // 文字列変換
#include "base/D3DResourceLeakChecker.h"// リソースリークの検出
#include "math/MyMath.h"                // 自作数学ライブラリ
#include "camera/DebugCamera.h"         // デバッグカメラ
#include "Camera/Camera.h"              // カメラ
#include "input/Input.h"                // 入力
#include "2d/SpriteCommon.h"            // スプライト共通部
#include "2d/Sprite.h"                  // スプライト
#include "3d/Object3dCommon.h"          // 3Dオブジェクト共通部
#include "3d/Object3d.h"                // 3Dオブジェクト
#include "3d/Model.h"                   // 3Dモデル
#include "3d/ModelManager.h"            // 3Dモデル管理
#include "Base/SrvManager.h"            // SRV管理
#include "Base/ImGuiManager.h"          // ImGui管理
#include "Particle/ParticleManager.h"   // パーティクル管理
#include "Particle/ParticleEmitter.h"   // パーティクルのエミッター

// ===== ライブラリのリンク(.lib は .cpp に書く) =====
#pragma comment(lib, "Dbghelp.lib")     // クラッシュダンプ
#pragma comment(lib, "dxguid.lib")      // DirectXのGUID
#pragma comment(lib, "dxcompiler.lib")  // シェーダーコンパイラ
#pragma comment(lib, "xaudio2.lib")     // 音声再生
#pragma comment(lib, "dinput8.lib")     // DirectInput


#pragma region デバッグ・ログ
// ====================================================
// クラッシュ時にダンプを出力する関数
// ====================================================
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

// ====================================================
// ログファイルを作成する関数(書き込み用ストリームを返す)
// ====================================================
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


#pragma region 描画用の構造体
// ライティング方式
enum LightingType {
	Lighting_None = 0,       // ライティングなし
	Lighting_Lambert = 1,    // Lambert
	Lighting_HalfLambert = 2 // Half Lambert
};

// マテリアル
struct Material {
	Vector4 color;
	int32_t lightingType;  // ライティング方式(LightingType)
	float padding[3];      // アライメント用の余白
	Matrix4x4 uvTransform; // UV変換行列
	float shininess;       // 光沢度
};

// 座標変換行列
struct TransformationMatrix {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Matrix4x4 WorldInverseTranspose;
};

// 平行光源
struct DirectionalLight {
	Vector4 color;      // ライトの色
	Vector3 direction;  // ライトの向き(単位ベクトル)
	float intensity;    // 輝度(明るさ)
};

// カメラ(位置をGPUへ送る)
struct CameraForGPU {
	Vector3 worldPosition;
};

// 点光源
struct PointLight {
	Vector4 color;    // ライトの色
	Vector3 position; // ライトの位置
	float intensity;  // 輝度(明るさ)
	float radius;     // 有効範囲
	float decay;      // 減衰係数
	float padding[2]; // アライメント用の余白
};

// スポットライト
struct SpotLight {
	Vector4 color;         // ライトの色
	Vector3 position;      // ライトの位置
	float intensity;       // 輝度(明るさ)
	Vector3 direction;     // ライトの向き(単位ベクトル)
	float distance;        // 有効距離
	float decay;           // 減衰係数
	float cosAngle;        // 照らす角度のcos
	float cosFalloffStart; // 減衰が始まる角度のcos
	float padding[2];      // アライメント用の余白
};

// ブレンドモード
enum BlendMode {
	kBlendModeNone,     // 0: ブレンドなし
	kBlendModeNormal,   // 1: 通常のαブレンド
	kBlendModeAdd,      // 2: 加算合成
	kBlendModeSubtract, // 3: 減算合成
	kBlendModeMultiply, // 4: 乗算合成
	kBlendModeScreen,   // 5: スクリーン合成
	kCountOfBlendModes, // ブレンドモードの数(モードとしては使わない)
};

// ブレンドモードごとのパイプラインステートを保持する配列
Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsPipelineStates[kCountOfBlendModes];
#pragma endregion


#pragma region 音声
// チャンクヘッダ
struct ChunkHeader {
	char id[4];   // チャンク毎のID
	int32_t size; // チャンクサイズ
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

// 音声データ
struct SoundData {
	WAVEFORMATEX wfex;       // 波形フォーマット
	BYTE* pBuffer;           // バッファの先頭アドレス
	unsigned int bufferSize; // バッファのサイズ
};

// ====================================================
// 音声データを読み込む関数
// ====================================================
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
	// JUNKチャンク等をスキップする処理(必要に応じて)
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

// ====================================================
// 音声データを解放する関数
// ====================================================
void SoundUnload(SoundData* soundData) {
	// バッファのメモリを解放
	delete[] soundData->pBuffer;

	soundData->pBuffer = 0;
	soundData->bufferSize = 0;
	soundData->wfex = {};
}

// ====================================================
// 音声を再生する関数
// ====================================================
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


// ====================================================
// Windowsアプリのエントリーポイント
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
	SrvManager* srvManager = nullptr;
	ImGuiManager* imGuiManager = nullptr;
	Input* input = nullptr;
	// 共通部
	SpriteCommon* spriteCommon = nullptr;
	Object3dCommon* object3dCommon = nullptr;
	// カメラ
	Camera* camera = nullptr;
	// 3Dオブジェクト
	Object3d* object3d = nullptr;
	Object3d* object3d2 = nullptr;
	// パーティクルのエミッター
	ParticleEmitter* particleEmitter = nullptr;
	ParticleEmitter* particleEmitter2 = nullptr;

	// ====================================================
	// デバッグ・ログ
	// ====================================================
	// クラッシュ時にダンプを出力する
	SetUnhandledExceptionFilter(ExportDump);
	// ログファイルの作成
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
	srvManager = new SrvManager();
	srvManager->Initialize(dxCommon);
	// ImGuiマネージャーの初期化
	imGuiManager = new ImGuiManager();
	imGuiManager->Initialize(winApp, dxCommon, srvManager);
	// デバイスとコマンドリストの取得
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
	// マスターボイスの生成
	result = xAudio2->CreateMasteringVoice(&masterVoice);
	// 音声の再生(使うときにコメントを外す)
	//SoundPlayWave(xAudio2.Get(), soundData1);

	// ====================================================
	// テクスチャ
	// ====================================================
	// テクスチャマネージャーの初期化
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
	// 3Dモデルマネージャーの初期化
	ModelManager::GetInstance()->Initialize(dxCommon);

	// ====================================================
	// カメラ
	// ====================================================
	// カメラの生成(3Dオブジェクトのデフォルトカメラに設定)
	camera = new Camera();
	camera->SetRotate({ 0.3f, 0.0f, 0.0f });
	camera->SetTranslate({ 0.0f, 4.0f, -10.0f });
	object3dCommon->SetDefaultCamera(camera);
	// デバッグカメラの初期化
	DebugCamera debugCamera;
	debugCamera.Initialize(input);

	// ====================================================
	// パーティクル
	// ====================================================
	// パーティクルマネージャーの初期化
	ParticleManager::GetInstance()->Initialize(dxCommon, srvManager);
	// パーティクルを映すカメラを設定
	ParticleManager::GetInstance()->SetCamera(camera);

	// ====================================================
	// 設定フラグ(ImGuiで切り替える用)
	// ====================================================
	bool useDebugCamera = false; // デバッグカメラ有効フラグ
#pragma endregion


#pragma region パイプラインの作成(ブレンドモード切り替え用)
#pragma region 共通の設定
	// ====================================================
	// InputLayout(頂点データの並び)
	// ====================================================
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
	rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK;  // 背面をカリング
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

	// RootParameter(7つ)
	D3D12_ROOT_PARAMETER rootParameters[7] = {};
	// [0] 座標変換行列用 (VertexShader / b0)
	rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
	rootParameters[0].Descriptor.ShaderRegister = 0;
	// [1] マテリアル用 (PixelShader / b0)
	rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[1].Descriptor.ShaderRegister = 0;
	// [2] テクスチャ用 (PixelShader / t0)
	rootParameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[2].DescriptorTable.pDescriptorRanges = descriptorRange;
	rootParameters[2].DescriptorTable.NumDescriptorRanges = _countof(descriptorRange);
	// [3] 平行光源用 (PixelShader / b1)
	rootParameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[3].Descriptor.ShaderRegister = 1;
	// [4] カメラ用 (PixelShader / b2)
	rootParameters[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[4].Descriptor.ShaderRegister = 2;
	// [5] 点光源用 (PixelShader / b3)
	rootParameters[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[5].Descriptor.ShaderRegister = 3;
	// [6] スポットライト用 (PixelShader / b4)
	rootParameters[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	rootParameters[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParameters[6].Descriptor.ShaderRegister = 4;
	// まとめる
	descriptionRootSignature.pParameters = rootParameters;
	descriptionRootSignature.NumParameters = _countof(rootParameters);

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

	// シリアライズ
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
		case kBlendModeNone: // ブレンドなし
			blendDesc.RenderTarget[0].BlendEnable = false;
			break;
		case kBlendModeNormal: // 通常αブレンド
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
			break;
		case kBlendModeAdd: // 加算合成
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
			break;
		case kBlendModeSubtract: // 減算合成
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_REV_SUBTRACT;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
			break;
		case kBlendModeMultiply: // 乗算合成
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_DEST_COLOR;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ZERO;
			break;
		case kBlendModeScreen: // スクリーン合成
			blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_INV_DEST_COLOR;
			blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
			break;
		}

		// --- DepthStencilState(深度) ---
		D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
		depthStencilDesc.DepthEnable = true;                          // 深度テストを有効化
		depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL; // 深度値を書き込む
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
#pragma endregion


#pragma region 3Dモデル(頂点データ)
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
	Model::ModelData terrainModel = Model::LoadObjFile("resources/terrain", "terrain.obj");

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

	// --- テクスチャの読み込み ---
	for (const auto& mesh : terrainModel.meshes) {
		TextureManager::GetInstance()->LoadTexture(mesh.material.textureFilePath);
	}
#pragma endregion
#pragma endregion


#pragma region 3Dモデル(マテリアル・行列)
#pragma region 球
	// ====================================================
	// 球
	// ====================================================
	// --- マテリアル ---
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResourceSphere =
		dxCommon->CreateBufferResource(sizeof(Material));
	Material* materialDataSphere = nullptr;
	materialResourceSphere->Map(0, nullptr, reinterpret_cast<void**>(&materialDataSphere));
	materialDataSphere->color = { 1.0f, 1.0f, 1.0f, 1.0f };  // 色(RGBA)
	materialDataSphere->lightingType = Lighting_HalfLambert; // ライティング方式
	materialDataSphere->uvTransform = MyMath::Identity();    // UV変換行列
	materialDataSphere->shininess = 50.0f;                   // 光沢度
	materialResourceSphere->Unmap(0, nullptr);

	// --- Transformと座標変換行列 ---
	Transform sphereTransform = { { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } };

	Microsoft::WRL::ComPtr<ID3D12Resource> sphereWvpResource =
		dxCommon->CreateBufferResource(sizeof(TransformationMatrix));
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
	materialDataTerrain->color = { 1.0f, 1.0f, 1.0f, 1.0f }; // 色(RGBA)
	materialDataTerrain->lightingType = Lighting_Lambert;    // ライティング方式
	materialDataTerrain->uvTransform = MyMath::Identity();   // UV変換行列
	materialDataTerrain->shininess = 50.0f;                  // 光沢度
	materialResourceTerrain->Unmap(0, nullptr);

	// --- Transformと座標変換行列 ---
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

	// --- 初期値 ---
	directionalLightData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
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

	// --- 初期値 ---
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

	// --- 初期値 ---
	spotLightData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	spotLightData->position = { 2.0f, 1.25f, 0.0f };
	spotLightData->distance = 7.0f;
	spotLightData->direction = MyMath::Normalize({ -1.0f, -1.0f, 0.0f });
	spotLightData->intensity = 4.0f;
	spotLightData->decay = 2.0f;
	spotLightData->cosAngle = std::cos(static_cast<float>(M_PI) / 3.0f);
	spotLightData->cosFalloffStart = std::cos(static_cast<float>(M_PI) / 6.0f);

	// --- 角度の初期値(ImGuiで変更する用) ---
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

	// --- 初期値 ---
	cameraData->worldPosition = camera->GetTranslate();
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

	// --- メインループで使えるようにリセットする ---
	hr = dxCommon->GetCommandAllocator()->Reset();
	assert(SUCCEEDED(hr));
	hr = commandList->Reset(dxCommon->GetCommandAllocator(), nullptr);
	assert(SUCCEEDED(hr));

	// --- 転送用の一時バッファを解放する ---
	TextureManager::GetInstance()->ReleaseIntermediateResources();
#pragma endregion


#pragma region 最初のシーンの初期化
	// ====================================================
	// 起動時のログ出力
	// ====================================================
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
	// 1つ目
	object3d = new Object3d();
	object3d->Initialize(object3dCommon);
	object3d->SetModel("plane.obj");

	// 2つ目
	object3d2 = new Object3d();
	object3d2->Initialize(object3dCommon);
	object3d2->SetModel("teapot.obj");
	object3d2->SetTranslate({ 3.0f, 0.0f, 0.0f });

	// ====================================================
	// パーティクルの初期化
	// ====================================================
	// 1つ目(uvCheckerを原点から0.5秒ごとに3個)
	ParticleManager::GetInstance()->CreateParticleGroup("uvChecker", "Resources/uvChecker.png");
	particleEmitter = new ParticleEmitter(
		"uvChecker",
		{ { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 0.0f } },
		3,
		0.5f);

	// 2つ目(monsterBallをX=3から0.5秒ごとに3個)
	ParticleManager::GetInstance()->CreateParticleGroup("monsterBall", "Resources/monsterBall.png");
	particleEmitter2 = new ParticleEmitter(
		"monsterBall",
		{ { 1.0f, 1.0f, 1.0f },{ 0.0f, 0.0f, 0.0f },{ 3.0f, 0.0f, 0.0f } },
		3,
		0.5f);

	// ====================================================
	// スプライトの初期化(5枚を横に並べる)
	// ====================================================
	std::vector<Sprite*> sprites;
	for (uint32_t i = 0; i < 5; ++i) {
		Sprite* sprite = new Sprite();
		std::string textureFilePath = (i % 2 == 0) ? "Resources/uvChecker.png" : "Resources/monsterBall.png";
		sprite->Initialize(spriteCommon, textureFilePath);
		sprite->SetPosition({ 200.0f * i, 0.0f });
		//sprite->SetSize({ 150.0f, 150.0f });
		sprites.push_back(sprite);
	}
#pragma endregion


	// ====================================================
	// メインループ
	// ====================================================
	while (true) {
#pragma region フレームの開始
		// --- Windowsのメッセージ処理 ---
		if (winApp->ProcessMessage()) {
			break; // メインループを抜ける
		}

		// --- 入力の更新 ---
		input->Update();

		// (確認用)0キーを押した瞬間にデバッグ出力
		if (input->TriggerKey(DIK_0)) {
			OutputDebugStringA("Hit 0\n");
		}
#pragma endregion


#pragma region ImGui
#ifdef USE_IMGUI
		// ====================================================
		// ImGuiの受付開始(毎フレーム最初に呼ぶ)
		// ====================================================
		imGuiManager->Begin();


#pragma region キー入力の確認
		// ====================================================
		// キー入力の確認
		// ====================================================
		ImGui::Begin("キー入力の確認");
		// --- PushKey(押しっぱなし)の確認 ---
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
		// ライト・カメラ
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
		// 角度の調整
		bool angleChanged = false;
		angleChanged |= ImGui::SliderAngle("スポットライトの角度", &spotAngle, 0.0f, 89.0f);
		angleChanged |= ImGui::SliderAngle("スポットライトの減衰", &falloffStartAngle, 0.0f, 89.0f);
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
#pragma endregion


#pragma region 3Dオブジェクト用カメラ
		// ====================================================
		// 3Dオブジェクト用カメラ(デフォルトカメラ)
		// ====================================================
		ImGui::Begin("3Dオブジェクト用カメラ");
		{
			Vector3 cameraRotate = camera->GetRotate();
			Vector3 cameraTranslate = camera->GetTranslate();
			if (ImGui::DragFloat3("回転", &cameraRotate.x, 0.01f)) {
				camera->SetRotate(cameraRotate);
			}
			if (ImGui::DragFloat3("位置", &cameraTranslate.x, 0.1f)) {
				camera->SetTranslate(cameraTranslate);
			}
		}
		ImGui::End();
#pragma endregion


#pragma region 球
		// ====================================================
		// 球
		// ====================================================
		ImGui::Begin("球");
		// ----------------------------------------------------
		// 球のTransform
		// ----------------------------------------------------
		ImGui::SeparatorText("球のトランスフォーム");
		ImGui::DragFloat3("球の位置", &sphereTransform.translate.x, 0.1f);
		ImGui::SliderAngle("X軸回転", &sphereTransform.rotate.x);
		ImGui::SliderAngle("Y軸回転", &sphereTransform.rotate.y);
		ImGui::SliderAngle("Z軸回転", &sphereTransform.rotate.z);
		ImGui::DragFloat3("サイズ", &sphereTransform.scale.x, 0.1f, 0.01f, 10.0f);

		// ----------------------------------------------------
		// FPS表示
		// ----------------------------------------------------
		ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);

		// ----------------------------------------------------
		// 球の色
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
		// スプライト(1枚ずつの設定)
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
		// ImGuiのデモウィンドウ(使い方の見本)
		// ====================================================
		ImGui::ShowDemoWindow();
#endif
#pragma endregion


#pragma region 更新処理
		// ====================================================
		// カメラの更新(3Dオブジェクトより先に更新する)
		// ====================================================
		camera->Update();
		debugCamera.Update();

		// --- ビュー行列(デバッグカメラ / 通常カメラを切り替え) ---
		Matrix4x4 viewMatrix = camera->GetViewMatrix();
		if (useDebugCamera) {
			viewMatrix = debugCamera.GetViewMatrix();
		}

		// --- プロジェクション行列(遠近感) ---
		Matrix4x4 projectionMatrix = camera->GetProjectionMatrix();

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
		Matrix4x4 sphereWorldMatrix = MyMath::MakeAffineMatrix(sphereTransform.scale, sphereTransform.rotate, sphereTransform.translate);
		Matrix4x4 fenceWvpMatrix = MyMath::Multiply(sphereWorldMatrix, MyMath::Multiply(viewMatrix, projectionMatrix));
		sphereWvpData->World = sphereWorldMatrix;
		sphereWvpData->WVP = fenceWvpMatrix;
		sphereWvpData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(sphereWorldMatrix));

		// ====================================================
		// フィールドの行列
		// ====================================================
		Matrix4x4 terrainWorldMatrix = MyMath::MakeAffineMatrix(terrainTransform.scale, terrainTransform.rotate, terrainTransform.translate);
		Matrix4x4 terrainWvpMatrix = MyMath::Multiply(terrainWorldMatrix, MyMath::Multiply(viewMatrix, projectionMatrix));
		terrainWvpData->World = terrainWorldMatrix;
		terrainWvpData->WVP = terrainWvpMatrix;
		terrainWvpData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(terrainWorldMatrix));

		// ====================================================
		// スプライトの更新
		// ====================================================
		for (Sprite* sprite : sprites) {
			sprite->Update();
		}

		// ====================================================
		// パーティクルの更新
		// ====================================================
		// (確認用)スペースキーでパーティクルを発生
		if (input->TriggerKey(DIK_SPACE)) {
			ParticleManager::GetInstance()->Emit("uvChecker", { 0.0f, 0.0f, 0.0f }, 10);
		}

		// エミッターの更新
		particleEmitter->Update();
		particleEmitter2->Update();
		// パーティクルマネージャーの更新
		ParticleManager::GetInstance()->Update();

		// ====================================================
		// 3Dオブジェクトの更新
		// ====================================================
		object3d->Update();
		object3d2->Update();
#pragma endregion


		// ====================================================
		// ImGuiの受付終了(描画の前に呼ぶ)
		// ====================================================
		imGuiManager->End();


#pragma region 描画処理
		// ====================================================
		// 描画前処理
		// ====================================================
		dxCommon->PreDraw();
		srvManager->PreDraw();


#pragma region 3Dオブジェクト・パーティクルの描画
		// ====================================================
		// 3Dオブジェクトの描画
		// ====================================================
		object3dCommon->PreDraw();

		// ライト・カメラのCBufferをセット
		commandList->SetGraphicsRootConstantBufferView(4, cameraResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(5, pointLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(6, spotLightResource->GetGPUVirtualAddress());

		// 描画
		object3d->Draw();
		object3d2->Draw();

		// ====================================================
		// パーティクルの描画
		// ====================================================
		ParticleManager::GetInstance()->Draw();
#pragma endregion


		// ====================================================
		// 球の描画
		// ====================================================
		/* (今は使っていない)
		commandList->SetGraphicsRootSignature(rootSignature.Get());
		commandList->SetPipelineState(graphicsPipelineStates[kBlendModeNone].Get());
		commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		commandList->IASetVertexBuffers(0, 1, &sphereVertexBufferView);
		commandList->IASetIndexBuffer(&sphereIndexBufferView);

		commandList->SetGraphicsRootConstantBufferView(0, sphereWvpResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(1, materialResourceSphere->GetGPUVirtualAddress());
		commandList->SetGraphicsRootDescriptorTable(2, TextureManager::GetInstance()->GetSrvHandleGPU("Resources/monsterBall.png"));
		commandList->SetGraphicsRootConstantBufferView(3, directionalLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(4, cameraResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(5, pointLightResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(6, spotLightResource->GetGPUVirtualAddress());

		commandList->DrawIndexedInstanced(kSphereIndexCount, 1, 0, 0, 0);

		// ====================================================
		// フィールドの描画
		// ====================================================
		commandList->SetGraphicsRootConstantBufferView(0, terrainWvpResource->GetGPUVirtualAddress());
		commandList->SetGraphicsRootConstantBufferView(1, materialResourceTerrain->GetGPUVirtualAddress());

		for (const auto& mesh : terrainModel.meshes) {
			commandList->IASetVertexBuffers(0, 1, &mesh.vertexBufferView);
			commandList->SetGraphicsRootDescriptorTable(2, TextureManager::GetInstance()->GetSrvHandleGPU(mesh.material.textureFilePath));
			commandList->DrawInstanced(static_cast<UINT>(mesh.vertices.size()), 1, 0, 0);
		}
		*/


#pragma region スプライトの描画
		// ====================================================
		// スプライトの描画
		// ====================================================
		// 描画準備
		spriteCommon->PreDraw();

		// ライト・カメラのCBufferをセット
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
	}


#pragma region 解放処理
	// ====================================================
	// 音声
	// ====================================================
	xAudio2.Reset();          // XAudio2
	//SoundUnload(&soundData1); // 音声データ

	// ====================================================
	// スプライト
	// ====================================================
	for (Sprite* sprite : sprites) {
		delete sprite;
	}
	delete spriteCommon;

	// ====================================================
	// 3Dオブジェクト・3Dモデル・カメラ
	// ====================================================
	delete object3d;
	delete object3d2;
	delete object3dCommon;
	delete camera;
	ModelManager::GetInstance()->Finalize();

	// ====================================================
	// パーティクル
	// ====================================================
	delete particleEmitter;
	delete particleEmitter2;
	ParticleManager::GetInstance()->Finalize();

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
	delete input;       // 入力
	delete dxCommon;    // DirectX
	winApp->Finalize(); // WindowsAPIの終了処理
	delete winApp;      // WindowsAPI

	CoUninitialize();   // COMの終了処理
#pragma endregion


	return 0;
};
