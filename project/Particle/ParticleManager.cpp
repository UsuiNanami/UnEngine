#include "ParticleManager.h"
#include "base/DirectXCommon.h"
#include "base/Logger.h"
#include "Base/SrvManager.h"
#include "Camera/Camera.h"
#include "base/TextureManager.h"
#include <cassert>
#include <cstring>

// 静的メンバ変数の実体
ParticleManager* ParticleManager::instance = nullptr;

// ====================================================
// シングルトンインスタンスの取得
// ====================================================
ParticleManager* ParticleManager::GetInstance() {
	if (instance == nullptr) {
		instance = new ParticleManager;
	}
	return instance;
}

// ====================================================
// 終了
// ====================================================
void ParticleManager::Finalize() {
	delete instance;
	instance = nullptr;
}

// ====================================================
// 初期化
// ====================================================
void ParticleManager::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager) {
	// 引数を記録
	dxCommon_ = dxCommon;
	srvManager_ = srvManager;

	// ランダムエンジンの初期化
	std::random_device seedGenerator;
	randomEngine.seed(seedGenerator());

	// パイプラインの生成
	CreateGraphicsPipeline();

	// 頂点データの初期化(板ポリ)
	vertices.push_back({ { -1.0f,  1.0f, 0.0f, 1.0f },{ 0.0f, 0.0f },{ 0.0f, 0.0f, -1.0f } });
	vertices.push_back({ { 1.0f,  1.0f, 0.0f, 1.0f },{ 1.0f, 0.0f },{ 0.0f, 0.0f, -1.0f } });
	vertices.push_back({ { -1.0f, -1.0f, 0.0f, 1.0f },{ 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f } });
	vertices.push_back({ { -1.0f, -1.0f, 0.0f, 1.0f },{ 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f } });
	vertices.push_back({ { 1.0f,  1.0f, 0.0f, 1.0f },{ 1.0f, 0.0f },{ 0.0f, 0.0f, -1.0f } });
	vertices.push_back({ { 1.0f, -1.0f, 0.0f, 1.0f },{ 1.0f, 1.0f },{ 0.0f, 0.0f, -1.0f } });

	// 頂点リソースの生成
	vertexResource = dxCommon_->CreateBufferResource(sizeof(VertexData) * vertices.size());

	// 頂点バッファビュー(VBV)の作成
	vertexBufferView.BufferLocation = vertexResource->GetGPUVirtualAddress();
	vertexBufferView.SizeInBytes = UINT(sizeof(VertexData) * vertices.size());
	vertexBufferView.StrideInBytes = sizeof(VertexData);

	// 頂点リソースに頂点データを書き込む
	VertexData* vertexData = nullptr;
	vertexResource->Map(0, nullptr, reinterpret_cast<void**>(&vertexData));
	std::memcpy(vertexData, vertices.data(), sizeof(VertexData) * vertices.size());
	vertexResource->Unmap(0, nullptr);

	// マテリアル用リソースの生成
	materialResource = dxCommon_->CreateBufferResource(sizeof(Material));
	materialResource->Map(0, nullptr, reinterpret_cast<void**>(&materialData));
	materialData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	materialData->lightingType = 0;
	materialData->uvTransform = MyMath::Identity();
}

// ====================================================
// ルートシグネチャの作成
// ====================================================
void ParticleManager::CreateRootSignature() {
	D3D12_ROOT_SIGNATURE_DESC descriptionRootSignatureParticle{};
	descriptionRootSignatureParticle.Flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

	// テクスチャ用の DescriptorRange(t0)
	D3D12_DESCRIPTOR_RANGE descriptorRange[1] = {};
	descriptorRange[0].BaseShaderRegister = 0;
	descriptorRange[0].NumDescriptors = 1;
	descriptorRange[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descriptorRange[0].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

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
	// [2] テクスチャ用 (PixelShader / t0)
	rootParametersParticle[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParametersParticle[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
	rootParametersParticle[2].DescriptorTable.pDescriptorRanges = descriptorRange;
	rootParametersParticle[2].DescriptorTable.NumDescriptorRanges = _countof(descriptorRange);
	// まとめる
	descriptionRootSignatureParticle.pParameters = rootParametersParticle;
	descriptionRootSignatureParticle.NumParameters = _countof(rootParametersParticle);

	// サンプラー
	D3D12_STATIC_SAMPLER_DESC staticSamplers[1] = {};
	staticSamplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
	staticSamplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	staticSamplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
	staticSamplers[0].MaxLOD = D3D12_FLOAT32_MAX;
	staticSamplers[0].ShaderRegister = 0;
	staticSamplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	descriptionRootSignatureParticle.pStaticSamplers = staticSamplers;
	descriptionRootSignatureParticle.NumStaticSamplers = _countof(staticSamplers);

	// シリアライズ
	ID3DBlob* signatureBlobParticle = nullptr;
	ID3DBlob* errorBlobParticle = nullptr;
	HRESULT hr = D3D12SerializeRootSignature(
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
	hr = dxCommon_->GetDevice()->CreateRootSignature(
		0,
		signatureBlobParticle->GetBufferPointer(),
		signatureBlobParticle->GetBufferSize(),
		IID_PPV_ARGS(&rootSignature)
	);
	assert(SUCCEEDED(hr));
}

// ====================================================
// グラフィックスパイプラインの作成
// ====================================================
void ParticleManager::CreateGraphicsPipeline() {
	// ルートシグネチャの作成(先に作っておく)
	CreateRootSignature();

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
	D3D12_INPUT_LAYOUT_DESC inputLayoutDesc{};
	inputLayoutDesc.pInputElementDescs = inputElementDescs;
	inputLayoutDesc.NumElements = _countof(inputElementDescs);

	// ====================================================
	// RasterizerState(ポリゴンの塗り方)
	// ====================================================
	D3D12_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK;  // 背面をカリング
	rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID; // ポリゴンは塗りつぶす

	// ====================================================
	// パーティクル用 シェーダーのコンパイル
	// ====================================================
	// 頂点シェーダー
	Microsoft::WRL::ComPtr<IDxcBlob> particleVertexShaderBlob =
		dxCommon_->CompileShader(L"Resources/shaders/Particle.VS.hlsl",
			L"vs_6_0");
	assert(particleVertexShaderBlob != nullptr);
	// ピクセルシェーダー
	Microsoft::WRL::ComPtr<IDxcBlob> particlePixelShaderBlob =
		dxCommon_->CompileShader(L"Resources/shaders/Particle.PS.hlsl",
			L"ps_6_0");
	assert(particlePixelShaderBlob != nullptr);

	// ====================================================
	// パーティクル用 PSO
	// ====================================================
	// --- BlendState(加算合成) ---
	D3D12_BLEND_DESC particleBlendDesc{};
	particleBlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL; // RGBAのどこに書き込むか
	particleBlendDesc.RenderTarget[0].BlendEnable = true;                                   // ブレンドを有効化
	particleBlendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;                     // 描く側のブレンド係数
	particleBlendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;                         // ブレンドの演算方法
	particleBlendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;                          // 背景側のブレンド係数
	particleBlendDesc.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;                      // 描く側のαのブレンド係数
	particleBlendDesc.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;                    // αのブレンドの演算方法
	particleBlendDesc.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;                    // 背景側のαのブレンド係数

	// --- DepthStencilState(深度は書き込まない) ---
	D3D12_DEPTH_STENCIL_DESC particleDepthStencilDesc{};
	particleDepthStencilDesc.DepthEnable = true; // 深度テストを有効化
	particleDepthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	particleDepthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;

	// --- PSOの設定をまとめる ---
	D3D12_GRAPHICS_PIPELINE_STATE_DESC particlePsoDesc{};
	particlePsoDesc.pRootSignature = rootSignature.Get();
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
	HRESULT hr = dxCommon_->GetDevice()->CreateGraphicsPipelineState(&particlePsoDesc, IID_PPV_ARGS(&pipelineState));
	assert(SUCCEEDED(hr));
}

// ====================================================
// パーティクルグループの生成
// ====================================================
void ParticleManager::CreateParticleGroup(const std::string name, const std::string textureFilePath) {
	// 登録済みの名前かチェック
	assert(!particleGroups.contains(name));

	// 新たな空のパーティクルグループを作成し、コンテナに登録
	ParticleGroup& group = particleGroups[name];

	// マテリアルデータにテクスチャファイルパスを設定
	group.materialData.textureFilePath = textureFilePath;

	// テクスチャを読み込む
	TextureManager::GetInstance()->LoadTexture(textureFilePath);

	// マテリアルデータにテクスチャのSRVインデックスを記録
	group.materialData.textureSrvIndex = TextureManager::GetInstance()->GetSrvIndex(textureFilePath);

	// インスタンシング用リソースの生成
	group.instancingResource = dxCommon_->CreateBufferResource(sizeof(ParticleForGPU) * kNumMaxInstance);
	// 書き込むためのアドレスを取得
	group.instancingResource->Map(0, nullptr, reinterpret_cast<void**>(&group.instancingData));
	// 初期値(単位行列・白)を書き込んでおく
	for (uint32_t index = 0; index < kNumMaxInstance; ++index) {
		group.instancingData[index].WVP = MyMath::Identity();
		group.instancingData[index].World = MyMath::Identity();
		group.instancingData[index].color = { 1.0f, 1.0f, 1.0f, 1.0f };
	}

	// インスタンシング用にSRVを確保してSRVインデックスを記録
	group.instancingSrvIndex = srvManager_->Allocate();

	// SRVの生成(StructuredBuffer用)
	srvManager_->CreateSRVforStructuredBuffer(
		group.instancingSrvIndex,
		group.instancingResource.Get(),
		kNumMaxInstance,
		sizeof(ParticleForGPU));
}

// ====================================================
// 点がAABBの範囲内に入っているか判定する
// ====================================================
bool ParticleManager::IsCollision(const AABB& aabb, const Vector3& point) {
	return (point.x >= aabb.min.x && point.x <= aabb.max.x) &&
		(point.y >= aabb.min.y && point.y <= aabb.max.y) &&
		(point.z >= aabb.min.z && point.z <= aabb.max.z);
}

// ====================================================
// 更新
// ====================================================
void ParticleManager::Update() {
	// カメラがなければ何もしない
	if (!camera_) {
		return;
	}

	// ====================================================
	// ビュー行列とプロジェクション行列をカメラから取得
	// ====================================================
	const Matrix4x4& viewMatrix = camera_->GetViewMatrix();
	const Matrix4x4& viewProjectionMatrix = camera_->GetViewProjectionMatrix();

	// ====================================================
	// ビルボード行列の計算(カメラの回転だけを取り出す)
	// ====================================================
	Matrix4x4 billboardMatrix = MyMath::Identity();
	if (useBillboard) {
		billboardMatrix = MyMath::Inverse(viewMatrix); // = カメラのワールド行列
		billboardMatrix.m[3][0] = 0.0f;                // 平行移動成分はいらない
		billboardMatrix.m[3][1] = 0.0f;
		billboardMatrix.m[3][2] = 0.0f;
	}

	// ====================================================
	// 全てのパーティクルグループについて処理する
	// ====================================================
	for (auto& [name, group] : particleGroups) {

		// このグループで今回描画する数
		group.numInstance = 0;

		// グループ内の全てのパーティクルについて処理する
		for (std::list<Particle>::iterator particleIterator = group.particles.begin();
			particleIterator != group.particles.end(); ) {

			// --- 寿命に達していたらグループから外す ---
			if ((*particleIterator).lifeTime <= (*particleIterator).currentTime) {
				particleIterator = group.particles.erase(particleIterator);
				continue;
			}

			// --- 場の影響を計算(加速) ---
			if (useAccelerationField) {
				if (IsCollision(accelerationField.area, (*particleIterator).transform.translate)) {
					(*particleIterator).velocity.x += accelerationField.acceleration.x * kDeltaTime;
					(*particleIterator).velocity.y += accelerationField.acceleration.y * kDeltaTime;
					(*particleIterator).velocity.z += accelerationField.acceleration.z * kDeltaTime;
				}
			}

			// --- 移動処理(速度を座標に加算) ---
			(*particleIterator).transform.translate.x += (*particleIterator).velocity.x * kDeltaTime;
			(*particleIterator).transform.translate.y += (*particleIterator).velocity.y * kDeltaTime;
			(*particleIterator).transform.translate.z += (*particleIterator).velocity.z * kDeltaTime;

			// --- 経過時間を加算 ---
			(*particleIterator).currentTime += kDeltaTime;

			// --- インスタンシング用データ1個分の書き込み(最大数まで) ---
			if (group.numInstance < kNumMaxInstance) {
				// ワールド行列を計算
				Matrix4x4 scaleMatrix = MyMath::MakeAffineMatrix(
					(*particleIterator).transform.scale, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f });
				Matrix4x4 translateMatrix = MyMath::MakeAffineMatrix(
					{ 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, (*particleIterator).transform.translate);
				Matrix4x4 worldMatrix = MyMath::Multiply(scaleMatrix, MyMath::Multiply(billboardMatrix, translateMatrix));

				// ワールドビュープロジェクション行列を合成
				Matrix4x4 worldViewProjectionMatrix = MyMath::Multiply(worldMatrix, viewProjectionMatrix);

				// 書き込み
				group.instancingData[group.numInstance].WVP = worldViewProjectionMatrix;
				group.instancingData[group.numInstance].World = worldMatrix;
				group.instancingData[group.numInstance].color = (*particleIterator).color;
				// 寿命に合わせてだんだん透明にする
				float alpha = 1.0f - ((*particleIterator).currentTime / (*particleIterator).lifeTime);
				group.instancingData[group.numInstance].color.w = alpha;

				++group.numInstance;
			}

			++particleIterator;
		}
	}
}

// ====================================================
// 描画
// ====================================================
void ParticleManager::Draw() {
	ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

	// ルートシグネチャを設定
	commandList->SetGraphicsRootSignature(rootSignature.Get());
	// PSO(PipelineStateObject)を設定
	commandList->SetPipelineState(pipelineState.Get());
	// プリミティブトポロジー(描画形状)を設定
	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	// VBV(VertexBufferView)を設定
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView);
	// マテリアル(PS / b0)を設定
	commandList->SetGraphicsRootConstantBufferView(1, materialResource->GetGPUVirtualAddress());

	// 全てのパーティクルグループについて処理する
	for (auto& [name, group] : particleGroups) {
		// 描画するものがなければスキップ
		if (group.numInstance == 0) {
			continue;
		}
		// テクスチャのSRVのDescriptorTableを設定(PS / t0)
		srvManager_->SetGraphicsRootDescriptorTable(2, group.materialData.textureSrvIndex);
		// インスタンシングデータのSRVのDescriptorTableを設定(VS / t0)
		srvManager_->SetGraphicsRootDescriptorTable(0, group.instancingSrvIndex);
		// DrawCall(インスタンシング描画)
		commandList->DrawInstanced(static_cast<UINT>(vertices.size()), group.numInstance, 0, 0);
	}
}

// ====================================================
// パーティクルを1つ生成する
// ====================================================
ParticleManager::Particle ParticleManager::MakeNewParticle(const Vector3& translate) {
	std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);
	std::uniform_real_distribution<float> distColor(0.0f, 1.0f);
	std::uniform_real_distribution<float> distTime(1.0f, 3.0f);

	Particle particle;
	particle.transform.scale = { 1.0f, 1.0f, 1.0f };
	particle.transform.rotate = { 0.0f, 0.0f, 0.0f };
	// 基準位置 + ランダムなずれ
	particle.transform.translate = {
		translate.x + distribution(randomEngine),
		translate.y + distribution(randomEngine),
		translate.z + distribution(randomEngine) };
	// 速度をランダムに設定
	particle.velocity = { distribution(randomEngine), distribution(randomEngine), distribution(randomEngine) };
	// 色をランダムに設定
	particle.color = { distColor(randomEngine), distColor(randomEngine), distColor(randomEngine), 1.0f };
	// 生存時間をランダムに設定(1秒～3秒)
	particle.lifeTime = distTime(randomEngine);
	particle.currentTime = 0.0f;

	return particle;
}

// ====================================================
// パーティクルの発生
// ====================================================
void ParticleManager::Emit(const std::string name, const Vector3& position, uint32_t count) {
	// 登録済みのパーティクルグループ名かチェック
	assert(particleGroups.contains(name));

	// 指定されたグループを取得
	ParticleGroup& group = particleGroups[name];

	// 新たなパーティクルを作成し、指定されたグループに登録
	for (uint32_t i = 0; i < count; ++i) {
		group.particles.push_back(MakeNewParticle(position));
	}
}
