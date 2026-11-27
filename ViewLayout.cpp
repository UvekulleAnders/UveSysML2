#include "pch.h"
#include "ViewLayout.h"

#include <winrt/Windows.Data.Json.h>

#include <fstream>
#include <iterator>
#include <stdexcept>

namespace
{
	std::wstring DecodeUtf8(std::string const& text)
	{
		if (text.empty()) return {};
		auto const required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
		if (!required) throw std::runtime_error("The view file is not valid UTF-8.");
		std::wstring result(static_cast<std::size_t>(required), L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), required);
		return result;
	}

	std::string EncodeUtf8(std::wstring const& text)
	{
		if (text.empty()) return {};
		auto const required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
		if (!required) throw std::runtime_error("The view contains text that cannot be encoded as UTF-8.");
		std::string result(static_cast<std::size_t>(required), '\0');
		WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), required, nullptr, nullptr);
		return result;
	}

	std::filesystem::path SidecarPath(std::filesystem::path const& modelPath)
	{
		auto result = modelPath;
		result.replace_extension(L".uveviews.json");
		return result;
	}
}

namespace uve
{
	bool ViewLayout::Load(std::filesystem::path const& modelPath, std::wstring& error)
	{
		m_positions.clear();
		if (modelPath.empty()) return true;
		auto const path = SidecarPath(modelPath);
		if (!std::filesystem::exists(path)) return true;
		try
		{
			std::ifstream input(path, std::ios::binary);
			if (!input)
			{
				error = L"Could not open the view layout file.";
				return false;
			}
			std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
			auto const root = winrt::Windows::Data::Json::JsonObject::Parse(winrt::hstring{ DecodeUtf8(bytes) });
			auto const elements = root.GetNamedArray(L"elements");
			for (auto const& value : elements)
			{
				auto const entry = value.GetObject();
				auto const id = entry.GetNamedString(L"id");
				m_positions.emplace(std::wstring(id.c_str()), ElementPosition{
					entry.GetNamedNumber(L"x"),
					entry.GetNamedNumber(L"y")
				});
			}
			return true;
		}
		catch (winrt::hresult_error const& exception)
		{
			error = exception.message().c_str();
			return false;
		}
		catch (std::exception const& exception)
		{
			error = winrt::to_hstring(exception.what()).c_str();
			return false;
		}
	}

	bool ViewLayout::Save(std::filesystem::path const& modelPath, std::wstring& error) const
	{
		if (modelPath.empty()) return true;
		try
		{
			using namespace winrt::Windows::Data::Json;
			JsonObject root;
			root.Insert(L"version", JsonValue::CreateNumberValue(1));
			JsonArray elements;
			for (auto const& [id, position] : m_positions)
			{
				JsonObject entry;
				entry.Insert(L"id", JsonValue::CreateStringValue(winrt::hstring(id)));
				entry.Insert(L"x", JsonValue::CreateNumberValue(position.x));
				entry.Insert(L"y", JsonValue::CreateNumberValue(position.y));
				elements.Append(entry);
			}
			root.Insert(L"elements", elements);
			auto const serialized = root.Stringify();
			auto const bytes = EncodeUtf8(std::wstring(serialized.c_str()));
			std::ofstream output(SidecarPath(modelPath), std::ios::binary | std::ios::trunc);
			if (!output)
			{
				error = L"Could not create the view layout file.";
				return false;
			}
			output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
			if (!output)
			{
				error = L"Writing the view layout file failed.";
				return false;
			}
			return true;
		}
		catch (winrt::hresult_error const& exception)
		{
			error = exception.message().c_str();
			return false;
		}
		catch (std::exception const& exception)
		{
			error = winrt::to_hstring(exception.what()).c_str();
			return false;
		}
	}

	ElementPosition ViewLayout::Position(std::wstring const& elementId, std::size_t order) const
	{
		auto const found = m_positions.find(elementId);
		if (found != m_positions.end()) return found->second;
		auto const column = order % 3;
		auto const row = order / 3;
		return { 48.0 + static_cast<double>(column) * 280.0, 48.0 + static_cast<double>(row) * 170.0 };
	}

	void ViewLayout::SetPosition(std::wstring const& elementId, ElementPosition position)
	{
		m_positions.insert_or_assign(elementId, position);
	}

	void ViewLayout::RemapElementIds(std::vector<std::pair<std::wstring, std::wstring>> const& idChanges)
	{
		for (auto const& [oldId, newId] : idChanges)
		{
			auto const position = m_positions.find(oldId);
			if (position == m_positions.end()) continue;
			auto const value = position->second;
			m_positions.insert_or_assign(newId, value);
			m_positions.erase(position);
		}
	}

	void ViewLayout::Clear()
	{
		m_positions.clear();
	}
}
