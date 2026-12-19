#pragma once

#include <string>
#include <filesystem>

namespace uve::platform
{
	std::wstring NewGuid();
	bool CreateNewFile(std::filesystem::path const& path, std::string const& bytes, std::wstring& error);
}
