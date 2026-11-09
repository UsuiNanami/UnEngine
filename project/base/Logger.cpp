#include "Logger.h"
#include <windows.h>

namespace Logger {
	// ====================================================
	// ログを出力する
	// ====================================================
	void Log(const std::string& message) {
		OutputDebugStringA(message.c_str());
	}
}
