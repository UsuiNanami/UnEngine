#pragma once
#include "base/DirectXCommon.h"

// 3Dモデル共通部
class ModelCommon {
public:
	// 初期化
	void Initialize(DirectXCommon* dxCommon);
	// DirectXCommonの取得
	DirectXCommon* GetDxCommon() const { return dxCommon_; }

private:
	// DirectXCommonのポインタ
	DirectXCommon* dxCommon_ = nullptr;
};
