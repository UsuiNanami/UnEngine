#pragma once
#include <string>

// 文字列変換
namespace StringUtility {
	// stringをwstringに変換する
	std::wstring ConvertString(const std::string& str);

	// wstringをstringに変換する
	std::string ConvertString(const std::wstring& str);
}
