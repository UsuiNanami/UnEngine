#pragma once
#include <string>
#include "math/MyMath.h"

// パーティクルエミッター(パーティクルの発生装置)
class ParticleEmitter {
public:
	// コンストラクタ
	ParticleEmitter(const std::string& name, const Transform& transform, uint32_t count, float frequency);

	// 更新
	void Update();

	// パーティクルの発生
	void Emit();

	// setter
	void SetTranslate(const Vector3& translate) { transform.translate = translate; }
	// getter
	const Vector3& GetTranslate() const { return transform.translate; }

private:
	std::string name;           // 発生させるパーティクルグループ名
	Transform transform;        // エミッターのTransform
	uint32_t count;             // 1回に発生させる数
	float frequency;            // 発生頻度(秒)
	float frequencyTime = 0.0f; // 頻度用の時刻

	// 1フレームの時間(60fps固定)
	static constexpr float kDeltaTime = 1.0f / 60.0f;
};
