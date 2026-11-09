#pragma once

// リソースリークの検出
class D3DResourceLeakChecker {
public:
	// デストラクタ(リソースリークをチェックする)
	~D3DResourceLeakChecker();
};
