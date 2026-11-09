#include "ParticleEmitter.h"
#include "ParticleManager.h"

// ====================================================
// コンストラクタ
// ====================================================
ParticleEmitter::ParticleEmitter(const std::string& name, const Transform& transform, uint32_t count, float frequency)
	: name(name)
	, transform(transform)
	, count(count)
	, frequency(frequency)
	, frequencyTime(0.0f)
{}

// ====================================================
// 更新
// ====================================================
void ParticleEmitter::Update() {
	// 時刻を進める
	frequencyTime += kDeltaTime;
	// 発生頻度を超えたら発生
	if (frequency <= frequencyTime) {
		Emit();
		// 余計に過ぎた時間も加味して頻度計算する
		frequencyTime -= frequency;
	}
}

// ====================================================
// パーティクルの発生
// ====================================================
void ParticleEmitter::Emit() {
	ParticleManager::GetInstance()->Emit(name, transform.translate, count);
}
