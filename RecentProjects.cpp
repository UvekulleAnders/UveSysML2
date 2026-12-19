#include "pch.h"
#include "RecentProjects.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <shlobj.h>

#pragma comment(lib, "Shell32.lib")

namespace
{
	std::wstring Utf8ToWide(std::string const& text)
	{
		if (text.empty()) return {};
		auto size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
		if (!size) return {};
		std::wstring result(static_cast<std::size_t>(size), L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), size);
		return result;
	}

	std::string WideToUtf8(std::wstring const& text)
	{
		if (text.empty()) return {};
		auto size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
		if (!size) return {};
		std::string result(static_cast<std::size_t>(size), '\0');
		WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
		return result;
	}

	std::string JsonEscape(std::wstring const& text)
	{
		auto utf8 = WideToUtf8(text);
		std::string result;
		for (unsigned char ch : utf8)
		{
			switch (ch)
			{
			case '"': result += "\\\""; break;
			case '\\': result += "\\\\"; break;
			case '\b': result += "\\b"; break;
			case '\f': result += "\\f"; break;
			case '\n': result += "\\n"; break;
			case '\r': result += "\\r"; break;
			case '\t': result += "\\t"; break;
			default: if (ch < 0x20) result += "\\u00" + std::string(ch < 16 ? "0" : "") + "??"; else result.push_back(static_cast<char>(ch));
			}
		}
		return result;
	}

	std::wstring JsonString(std::string const& text)
	{
		return Utf8ToWide(text);
	}

	std::wstring Normalize(std::wstring value)
	{
		std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch) { return towlower(ch); });
		return value;
	}

	bool FindString(std::string const& json, std::string const& key, std::wstring& value)
	{
		auto keyStart = json.find("\"" + key + "\"");
		if (keyStart == std::string::npos) return false;
		auto colon = json.find(':', keyStart);
		auto quote = json.find('"', colon);
		if (quote == std::string::npos) return false;
		size_t end = quote + 1;
		for (; end < json.size(); ++end)
		{
			if (json[end] != '"') continue;
			size_t slashCount = 0;
			for (size_t before = end; before > quote + 1 && json[before - 1] == '\\'; --before)
				++slashCount;
			if ((slashCount % 2) == 0) break;
		}
		if (end >= json.size()) return false;
		auto escaped = json.substr(quote + 1, end - quote - 1);
		std::string unescaped;
		for (size_t i = 0; i < escaped.size(); ++i)
		{
			if (escaped[i] == '\\' && i + 1 < escaped.size())
			{
				switch (escaped[++i])
				{
				case '"': unescaped.push_back('"'); break;
				case '\\': unescaped.push_back('\\'); break;
				case 'n': unescaped.push_back('\n'); break;
				case 'r': unescaped.push_back('\r'); break;
				case 't': unescaped.push_back('\t'); break;
				default: unescaped.push_back(escaped[i]); break;
				}
			}
			else unescaped.push_back(escaped[i]);
		}
		value = JsonString(unescaped);
		return true;
	}
}

namespace uve
{
	std::filesystem::path RecentProjects::DefaultPath()
	{
		PWSTR localAppData{};
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)))
		{
			std::filesystem::path result(localAppData);
			CoTaskMemFree(localAppData);
			return result / L"UveSysML2" / L"recent-projects.json";
		}
		return std::filesystem::temp_directory_path() / L"UveSysML2" / L"recent-projects.json";
	}

	void RecentProjects::Add(std::wstring const& name, std::filesystem::path const& location)
	{
		auto locationText = Normalize(location.wstring());
		m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&locationText](RecentProject const& item)
			{ return Normalize(item.location.wstring()) == locationText; }), m_items.end());
		m_items.insert(m_items.begin(), { name, location });
		if (m_items.size() > 5) m_items.resize(5);
	}

	bool RecentProjects::Load(std::filesystem::path const& path, std::wstring& error)
	{
		m_items.clear();
		if (!std::filesystem::exists(path)) return true;
		std::ifstream input(path, std::ios::binary);
		if (!input)
		{
			error = L"Could not read the recent-project list.";
			return false;
		}
		std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
		auto pos = json.find('{');
		while (pos != std::string::npos)
		{
			auto end = json.find('}', pos);
			if (end == std::string::npos) break;
			auto object = json.substr(pos, end - pos + 1);
			std::wstring name, location;
			if (FindString(object, "name", name) && FindString(object, "location", location))
			{
				m_items.push_back({ name, std::filesystem::path(location) });
				if (m_items.size() > 5) m_items.erase(m_items.begin());
			}
			pos = json.find('{', end + 1);
		}
		return true;
	}

	bool RecentProjects::Save(std::filesystem::path const& path, std::wstring& error) const
	{
		std::error_code fsError;
		std::filesystem::create_directories(path.parent_path(), fsError);
		if (fsError)
		{
			error = L"Could not create the recent-project directory.";
			return false;
		}
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			error = L"Could not save the recent-project list.";
			return false;
		}
		output << "{\"version\":1,\"projects\":[";
		for (size_t i = 0; i < m_items.size(); ++i)
		{
			if (i) output << ',';
			output << "{\"name\":\"" << JsonEscape(m_items[i].name)
				<< "\",\"location\":\"" << JsonEscape(m_items[i].location.wstring()) << "\"}";
		}
		output << "]}";
		if (!output)
		{
			error = L"Writing the recent-project list failed.";
			return false;
		}
		return true;
	}

	std::vector<RecentProject> const& RecentProjects::Items() const noexcept
	{
		return m_items;
	}
}
