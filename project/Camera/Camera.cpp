#include "Camera.h"
#include "base/WinApp.h"

// ====================================================
// 更新
// ====================================================
void Camera::Update() {
	// ワールド行列とビュー行列の計算
	worldMatrix = MyMath::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate);
	viewMatrix = MyMath::Inverse(worldMatrix);

	// プロジェクション行列の計算
	projectionMatrix = MyMath::MakePerspectiveFovMatrix(fovY, aspectRatio, nearClip, farClip);

	// 合成行列の計算
	viewProjectionMatrix = MyMath::Multiply(viewMatrix, projectionMatrix);
}

// ====================================================
// コンストラクタ
// ====================================================
Camera::Camera()
	: transform({ { 1.0f,1.0f,1.0f },{ 0.0f,0.0f,0.0f },{ 0.0f,0.0f,0.0f } })
	, fovY(0.45f)
	, aspectRatio(float(WinApp::kClientWidth) / float(WinApp::kClientHeight))
	, nearClip(0.1f)
	, farClip(100.0f)
	, worldMatrix(MyMath::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate))
	, viewMatrix(MyMath::Inverse(worldMatrix))
	, projectionMatrix(MyMath::MakePerspectiveFovMatrix(fovY, aspectRatio, nearClip, farClip))
	, viewProjectionMatrix(MyMath::Multiply(viewMatrix, projectionMatrix))
{}
