#pragma once
#include <d3d12.h>
#include <wrl.h>
#include <list>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
#include "math/MyMath.h"

// 前方宣言
class DirectXCommon;
class SrvManager;
class Camera;

// パーティクルマネージャー
class ParticleManager {
public:
	// シングルトンインスタンスの取得
	static ParticleManager* GetInstance();
	// 終了
	void Finalize();

	// 初期化
	void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);
	// 更新
	void Update();
	// 描画
	void Draw();

	// カメラの設定
	void SetCamera(Camera* camera) { camera_ = camera; }

	// パーティクルグループの生成
	void CreateParticleGroup(const std::string name, const std::string textureFilePath);

	// パーティクルの発生
	void Emit(const std::string name, const Vector3& position, uint32_t count);

private:
	// ===== シングルトン =====
	static ParticleManager* instance;

	ParticleManager() = default;
	~ParticleManager() = default;
	ParticleManager(ParticleManager&) = delete;
	ParticleManager& operator=(ParticleManager&) = delete;

	// ===== 構造体 =====
	// GPUに送るパーティクル1つ分のデータ
	struct ParticleForGPU {
		Matrix4x4 WVP;
		Matrix4x4 World;
		Vector4 color;
	};

	// パーティクル1つ分のデータ
	struct Particle {
		Transform transform; // 位置・回転・拡縮
		Vector3 velocity;    // 速度(m/s)
		Vector4 color;       // 色
		float lifeTime;      // 生存可能な時間(秒)
		float currentTime;   // 発生してからの経過時間(秒)
	};

	// マテリアルデータ
	struct MaterialData {
		std::string textureFilePath;  // テクスチャのパス
		uint32_t textureSrvIndex = 0; // テクスチャのSRVインデックス
	};

	// マテリアル
	struct Material {
		Vector4 color;
		int32_t lightingType;  // ライティング方式
		float padding[3];      // アライメント用の余白
		Matrix4x4 uvTransform; // UV変換行列
	};

	// パーティクルグループ
	struct ParticleGroup {
		MaterialData materialData;                                 // マテリアルデータ
		std::list<Particle> particles;                             // パーティクルのリスト
		uint32_t instancingSrvIndex = 0;                           // インスタンシングデータ用SRVインデックス
		Microsoft::WRL::ComPtr<ID3D12Resource> instancingResource; // インスタンシングリソース
		uint32_t numInstance = 0;                                  // インスタンス数
		ParticleForGPU* instancingData = nullptr;                  // 書き込むためのポインタ
	};

	// AABB(加速度フィールドの範囲)
	struct AABB {
		Vector3 min; // 最小点
		Vector3 max; // 最大点
	};

	// 加速度フィールド
	struct AccelerationField {
		Vector3 acceleration; // 加速度
		AABB area;            // 範囲
	};

	// ===== 当たり判定 =====
	// 点がAABBの範囲内に入っているか判定する
	static bool IsCollision(const AABB& aabb, const Vector3& point);

	// ===== 初期化の中身 =====
	// ルートシグネチャの作成
	void CreateRootSignature();
	// グラフィックスパイプラインの作成
	void CreateGraphicsPipeline();

	// ===== メンバ変数 =====
	// DirectXCommonのポインタ
	DirectXCommon* dxCommon_ = nullptr;
	// SRVマネージャーのポインタ
	SrvManager* srvManager_ = nullptr;

	// ランダムエンジン
	std::mt19937 randomEngine;

	// パイプライン
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState;

	// 頂点データ(板ポリ)
	std::vector<VertexData> vertices;
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource;
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};

	// パーティクルグループのコンテナ
	std::unordered_map<std::string, ParticleGroup> particleGroups;

	// 1グループの最大インスタンス数
	static const uint32_t kNumMaxInstance = 100;

	// パーティクルを映すカメラ
	Camera* camera_ = nullptr;

	// 1フレームの時間(60fps固定)
	static constexpr float kDeltaTime = 1.0f / 60.0f;

	// ビルボードを使うか
	bool useBillboard = true;

	// 加速度フィールド
	AccelerationField accelerationField = {
		{ 15.0f, 0.0f, 0.0f },                           // X方向に加速
		{ { -1.0f, -1.0f, -1.0f },{ 1.0f, 1.0f, 1.0f } } // 範囲
	};
	// 加速度フィールドを使うか
	bool useAccelerationField = false;

	// マテリアル用リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource;
	// マテリアル用リソース内のデータを指すポインタ
	Material* materialData = nullptr;

	// ===== パーティクルの生成 =====
	// パーティクルを1つ生成する
	Particle MakeNewParticle(const Vector3& translate);
};
