#pragma once
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#include "externals/imgui/imgui_impl_dx12.h"
#include "externals/imgui/imgui_impl_win32.h"
#endif

// 前方宣言
class WinApp;
class DirectXCommon;
class SrvManager;

// ImGuiマネージャー
class ImGuiManager {
public:
	// 初期化
	void Initialize(WinApp* winApp, DirectXCommon* dxCommon, SrvManager* srvManager);
	// 終了
	void Finalize();

	// ImGuiの受付開始
	void Begin();
	// ImGuiの受付終了
	void End();
	// 画面への描画
	void Draw();

private:
	// DirectXCommonのポインタ
	DirectXCommon* dxCommon_ = nullptr;
	// SRVマネージャーのポインタ
	SrvManager* srvManager_ = nullptr;
};
