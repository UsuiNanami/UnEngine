#pragma once
#include "math/MyMath.h"
#define DIRECTINPUT_VERSION 0x0800 // DirectInputのバージョン指定
#include <dinput.h>

// 前方宣言
class Input;

// デバッグカメラ
class DebugCamera {
public:
	// 初期化
	void Initialize(Input* input);
	// 更新
	void Update();

	// getter
	const Matrix4x4& GetViewMatrix() const { return viewMatrix_; }

private:
	// 累積回転行列
	Matrix4x4 matRot_ = MyMath::Identity();
	// ピボット座標
	Vector3 pivot_ = { 0.0f,0.0f,0.0f };
	// カメラとの距離
	float distance_ = 20.0f;
	// ローカル座標
	Vector3 translation_ = { 0,0,-20 };
	// ビュー行列
	Matrix4x4 viewMatrix_;
	// プロジェクション行列
	Matrix4x4 projectionMatrix_;

	// 速度設定
	float moveSpeed_ = 0.3f;    // 移動の速さ
	float rotateSpeed_ = 0.02f; // 回転の速さ

	// 入力
	Input* input_ = nullptr;
	// マウスデバイス
	IDirectInputDevice8* mouseDevice_ = nullptr;
};
