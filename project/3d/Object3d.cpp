#include "Object3d.h"
#include "Object3dCommon.h"
#include "base/TextureManager.h"
#include "ModelManager.h"
#include "Camera/Camera.h"
#include <fstream>
#include <sstream>
#include <cassert>
#include <cstring>

// ====================================================
// 初期化
// ====================================================
void Object3d::Initialize(Object3dCommon* object3dCommon) {
	// 引数を記録
	object3dCommon_ = object3dCommon;

	// 座標変換行列リソースの生成
	transformationMatrixResource = object3dCommon_->GetDxCommon()->CreateBufferResource(sizeof(TransformationMatrix));
	// 書き込むためのアドレスを取得して transformationMatrixData に割り当てる
	transformationMatrixResource->Map(0, nullptr, reinterpret_cast<void**>(&transformationMatrixData));
	// 単位行列を書き込んでおく
	transformationMatrixData->WVP = MyMath::Identity();
	transformationMatrixData->World = MyMath::Identity();
	transformationMatrixData->WorldInverseTranspose = MyMath::Identity();

	// 平行光源リソースの生成
	directionalLightResource = object3dCommon_->GetDxCommon()->CreateBufferResource(sizeof(DirectionalLight));
	// 平行光源リソースにデータを書き込むためのアドレスを取得して、平行光源構造体のポインタに割り当てる
	directionalLightResource->Map(0, nullptr, reinterpret_cast<void**>(&directionalLightData));
	// デフォルト値を書き込んでおく
	directionalLightData->color = { 1.0f, 1.0f, 1.0f, 1.0f };                    // 白
	directionalLightData->direction = MyMath::Normalize({ 0.0f, -1.0f, 0.0f });  // 真下向き
	directionalLightData->intensity = 1.0f;                                      // 明るさ

	// Transform変数を作る
	transform = { { 1.0f, 1.0f, 1.0f },{ 0.0f, 3.14159f, 0.0f },{ 0.0f, 0.0f, 0.0f } };

	// デフォルトカメラをセット
	this->camera = object3dCommon_->GetDefaultCamera();
}

// ====================================================
// 更新
// ====================================================
void Object3d::Update() {
	// Transformの更新
	transform.rotate.y += 0.01f;

	// Transform から WorldMatrix を作る
	Matrix4x4 worldMatrix = MyMath::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate);
	// WVP行列を作る(カメラがなくても処理は通るようにしておく)
	Matrix4x4 worldViewProjectionMatrix;
	if (camera) {
		const Matrix4x4& viewProjectionMatrix = camera->GetViewProjectionMatrix();
		worldViewProjectionMatrix = MyMath::Multiply(worldMatrix, viewProjectionMatrix);
	}
	else {
		worldViewProjectionMatrix = worldMatrix;
	}

	// 行列を書き込む
	transformationMatrixData->WVP = worldViewProjectionMatrix;
	transformationMatrixData->World = worldMatrix;
	transformationMatrixData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(worldMatrix));
}

// ====================================================
// 描画
// ====================================================
void Object3d::Draw() {
	ID3D12GraphicsCommandList* commandList = object3dCommon_->GetDxCommon()->GetCommandList();

	// 座標変換行列 CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(0, transformationMatrixResource->GetGPUVirtualAddress());
	// 平行光源 CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(3, directionalLightResource->GetGPUVirtualAddress());

	// 3Dモデルが割り当てられていれば描画する
	if (model) {
		model->Draw();
	}
}

// ====================================================
// モデルを検索してセットする
// ====================================================
void Object3d::SetModel(const std::string& filePath) {
	model = ModelManager::GetInstance()->FindModel(filePath);
}
