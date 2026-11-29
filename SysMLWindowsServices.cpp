#include "pch.h"
#include "SysMLModel.h"
#include "SysMLPlatform.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <stdexcept>

#pragma comment(lib, "Ole32.lib")

namespace
{
	std::wstring DecodeUtf8(std::string const& text)
	{
		if (text.empty()) return {};
		auto const required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
		if (!required) throw std::runtime_error("The SysML file is not valid UTF-8.");
		std::wstring result(static_cast<std::size_t>(required), L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), required);
		if (result.front() == 0xFEFF) result.erase(result.begin());
		return result;
	}

	std::string EncodeUtf8(std::wstring const& text)
	{
		if (text.empty()) return {};
		auto const required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
		if (!required) throw std::runtime_error("The model contains text that cannot be encoded as UTF-8.");
		std::string result(static_cast<std::size_t>(required), '\0');
		WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), required, nullptr, nullptr);
		return result;
	}
}

namespace uve::platform
{
	std::wstring NewGuid()
	{
		GUID guid{};
		if (FAILED(CoCreateGuid(&guid))) throw std::runtime_error("Could not create a unique ID.");
		wchar_t text[39]{};
		if (StringFromGUID2(guid, text, static_cast<int>(std::size(text))) != 39)
			throw std::runtime_error("Could not format a unique ID.");
		std::wstring result(text + 1, 36);
		std::transform(result.begin(), result.end(), result.begin(), towlower);
		return result;
	}
}

namespace uve
{
	bool SysMLModel::Open(std::filesystem::path const& path, std::wstring& error)
	{
		try
		{
			std::ifstream input(path, std::ios::binary);
			if (!input)
			{
				error = L"Could not open the selected file.";
				return false;
			}
			std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
			auto source = DecodeUtf8(bytes);
			m_source = std::move(source);
			m_path = path;
			Parse();
			return true;
		}
		catch (std::exception const& exception)
		{
			error = winrt::to_hstring(exception.what()).c_str();
			return false;
		}
	}

	bool SysMLModel::Save(std::filesystem::path const& path, std::wstring& error)
	{
		try
		{
			auto bytes = EncodeUtf8(m_source);
			std::ofstream output(path, std::ios::binary | std::ios::trunc);
			if (!output)
			{
				error = L"Could not create the selected file.";
				return false;
			}
			output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
			if (!output)
			{
				error = L"Writing the model file failed.";
				return false;
			}
			m_path = path;
			return true;
		}
		catch (std::exception const& exception)
		{
			error = winrt::to_hstring(exception.what()).c_str();
			return false;
		}
	}

	bool SysMLModel::Save(std::wstring& error)
	{
		if (m_path.empty())
		{
			error = L"Choose Save As to save this new model.";
			return false;
		}
		return Save(m_path, error);
	}
}
