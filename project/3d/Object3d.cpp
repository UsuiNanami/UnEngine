#include "Object3d.h"
#include "Object3dCommon.h"
#include "base/TextureManager.h"
#include "ModelManager.h"
#include <fstream>
#include <sstream>
#include <cassert>
#include <cstring> 

// ==============================
// 初期化
// ==============================
void Object3d::Initialize(Object3dCommon* object3dCommon) {
	object3dCommon_ = object3dCommon;
	// 座標変換行列リソースの作成
	transformationMatrixResource = object3dCommon_->GetDxCommon()->CreateBufferResource(sizeof(TransformationMatrix));
	// 書き込むためのアドレスを取得して transformationMatrixData に割り当てる
	transformationMatrixResource->Map(0, nullptr, reinterpret_cast<void**>(&transformationMatrixData));
	// 単位行列を書き込んでおく
	transformationMatrixData->WVP = MyMath::Identity();
	transformationMatrixData->World = MyMath::Identity();
	transformationMatrixData->WorldInverseTranspose = MyMath::Identity();


	// 平行光源リソースを作る
	directionalLightResource = object3dCommon_->GetDxCommon()->CreateBufferResource(sizeof(DirectionalLight));
	// 平行光源リソースにデータを書き込むためのアドレスを取得して、平行光源構造体のポインタに割り当てる
	directionalLightResource->Map(0, nullptr, reinterpret_cast<void**>(&directionalLightData));
	// デフォルト値を書き込んでおく
	directionalLightData->color = { 1.0f, 1.0f, 1.0f, 1.0f };                    // 白
	directionalLightData->direction = MyMath::Normalize({ 0.0f, -1.0f, 0.0f });  // 真下向き
	directionalLightData->intensity = 1.0f;                                      // 明るさ

	// Transform変数を作る
	transform = { { 1.0f, 1.0f, 1.0f },{ 0.0f, 3.14159f, 0.0f },{ 0.0f, 0.0f, 0.0f } };
	cameraTransform = { { 1.0f, 1.0f, 1.0f },{ 0.3f, 0.0f, 0.0f },{ 0.0f, 4.0f, -10.0f } };
}

// ==============================
// 更新
// ==============================
void Object3d::Update() {
	// Transformの更新
	transform.rotate.y += 0.01f;

	// Transform から WorldMatrix を作る
	Matrix4x4 worldMatrix = MyMath::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate);
	// cameraTransform から cameraMatrix を作る
	Matrix4x4 cameraMatrix = MyMath::MakeAffineMatrix(cameraTransform.scale, cameraTransform.rotate, cameraTransform.translate);
	// cameraMatrix から viewMatrix を作る
	Matrix4x4 viewMatrix = MyMath::Inverse(cameraMatrix);
	// ProjectionMatrix を作って透視投影行列を書き込む
	Matrix4x4 projectionMatrix = MyMath::MakePerspectiveFovMatrix(
		0.45f, float(WinApp::kClientWidth) / float(WinApp::kClientHeight), 0.1f, 100.0f);

	// 行列を書き込む
	transformationMatrixData->WVP = MyMath::Multiply(worldMatrix, MyMath::Multiply(viewMatrix, projectionMatrix));
	transformationMatrixData->World = worldMatrix;
	transformationMatrixData->WorldInverseTranspose = MyMath::Transpose(MyMath::Inverse(worldMatrix));
}

// ==============================
// 描画
// ==============================
void Object3d::Draw() {
	ID3D12GraphicsCommandList* commandList = object3dCommon_->GetDxCommon()->GetCommandList();

	// 座標変換行列 CBuffer の場所を設定
	commandList->SetGraphicsRootConstantBufferView(0, transformationMatrixResource->GetGPUVirtualAddress());
	// 平行光源 CBuffer の場所を設定
	commandList->SetGraphicsRootConstantBufferView(3, directionalLightResource->GetGPUVirtualAddress());

	// 3Dモデルが割り当てられていれば描画する
	if (model) {
		model->Draw();
	}
}

// ==============================
// モデルを検索してセットする
// ==============================
void Object3d::SetModel(const std::string& filePath) {
	model = ModelManager::GetInstance()->FindModel(filePath);
}