#include "pch.h"
#include "ViewLayout.h"
#include "SysMLPlatform.h"

#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>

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

	bool SamePath(std::filesystem::path const& first, std::filesystem::path const& second)
	{
		std::error_code error;
		if (std::filesystem::exists(first, error) && !error && std::filesystem::exists(second, error) && !error)
			return std::filesystem::equivalent(first, second, error) && !error;
		return std::filesystem::absolute(first).lexically_normal() == std::filesystem::absolute(second).lexically_normal();
	}
}

namespace uve
{
	bool ViewLayout::Load(std::filesystem::path const& modelPath, std::wstring& error,
		std::vector<std::pair<std::wstring, std::wstring>> const& legacyElementIds)
	{
		if (modelPath.empty())
		{
			Clear();
			return true;
		}
		auto const path = SidecarPath(modelPath);
		if (!std::filesystem::exists(path))
		{
			Clear();
			return true;
		}
		try
		{
			std::ifstream input(path, std::ios::binary);
			if (!input)
			{
				m_protectedPath = path;
				error = L"Could not open the view layout file.";
				return false;
			}
			std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
			auto const root = winrt::Windows::Data::Json::JsonObject::Parse(winrt::hstring{ DecodeUtf8(bytes) });
			auto const version = root.GetNamedNumber(L"version");
			if (version != 1 && version != 2)
			{
				error = L"Unsupported view layout version; the file will not be overwritten.";
				m_protectedPath = path;
				return false;
			}
			decltype(m_views) views;
			auto readElements = [&views](std::wstring const& viewId, winrt::Windows::Data::Json::JsonArray const& elements)
			{
				auto& positions = views[viewId];
				for (auto const& value : elements)
				{
					auto const entry = value.GetObject();
					auto const id = entry.GetNamedString(L"id");
					if (!positions.emplace(std::wstring(id.c_str()), ElementPosition{ entry.GetNamedNumber(L"x"), entry.GetNamedNumber(L"y") }).second)
						throw std::runtime_error("Duplicate element ID in view layout.");
				}
			};
			std::wstring activeView;
			if (version == 1) readElements(L"", root.GetNamedArray(L"elements"));
			else
			{
				activeView = root.GetNamedString(L"activeView").c_str();
				for (auto const& value : root.GetNamedArray(L"views"))
				{
					auto const entry = value.GetObject();
					std::wstring const id = entry.GetNamedString(L"id").c_str();
					if (views.find(id) != views.end()) throw std::runtime_error("Duplicate view ID in view layout.");
					readElements(id, entry.GetNamedArray(L"elements"));
				}
			}
			m_views = std::move(views);
			m_activeView = std::move(activeView);
			m_protectedPath.clear();
			if (!legacyElementIds.empty()) RemapElementIds(legacyElementIds);
			return true;
		}
		catch (winrt::hresult_error const& exception)
		{
			m_protectedPath = path;
			error = exception.message().c_str();
			return false;
		}
		catch (std::exception const& exception)
		{
			m_protectedPath = path;
			error = winrt::to_hstring(exception.what()).c_str();
			return false;
		}
	}

	bool ViewLayout::Save(std::filesystem::path const& modelPath, std::wstring& error) const
	{
		if (modelPath.empty()) return true;
		auto const path = SidecarPath(modelPath);
		if (!m_protectedPath.empty() && SamePath(path, m_protectedPath))
		{
			error = L"The view layout could not be loaded and will not be overwritten.";
			return false;
		}
		try
		{
			if (std::filesystem::exists(path))
			{
				ViewLayout existing;
				std::wstring validationError;
				if (!existing.Load(modelPath, validationError))
				{
					error = L"The existing view layout could not be loaded and will not be overwritten.";
					return false;
				}
			}
			using namespace winrt::Windows::Data::Json;
			JsonObject root;
			root.Insert(L"version", JsonValue::CreateNumberValue(2));
			root.Insert(L"activeView", JsonValue::CreateStringValue(winrt::hstring(m_activeView)));
			JsonArray views;
			for (auto const& [viewId, positions] : m_views)
			{
				JsonObject view;
				view.Insert(L"id", JsonValue::CreateStringValue(winrt::hstring(viewId)));
				JsonArray elements;
				for (auto const& [id, position] : positions)
				{
					JsonObject entry;
					entry.Insert(L"id", JsonValue::CreateStringValue(winrt::hstring(id)));
					entry.Insert(L"x", JsonValue::CreateNumberValue(position.x));
					entry.Insert(L"y", JsonValue::CreateNumberValue(position.y));
					elements.Append(entry);
				}
				view.Insert(L"elements", elements);
				views.Append(view);
			}
			root.Insert(L"views", views);
			auto const serialized = root.Stringify();
			auto const bytes = EncodeUtf8(std::wstring(serialized.c_str()));
			std::ofstream output(path, std::ios::binary | std::ios::trunc);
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

	bool ViewLayout::SaveNew(std::filesystem::path const& modelPath, std::wstring& error) const
	{
		if (modelPath.empty())
		{
			error = L"A model path is required for a new view layout.";
			return false;
		}
		try
		{
			using namespace winrt::Windows::Data::Json;
			JsonObject root;
			root.Insert(L"version", JsonValue::CreateNumberValue(2));
			root.Insert(L"activeView", JsonValue::CreateStringValue(winrt::hstring(m_activeView)));
			JsonArray views;
			for (auto const& [viewId, positions] : m_views)
			{
				JsonObject view;
				view.Insert(L"id", JsonValue::CreateStringValue(winrt::hstring(viewId)));
				JsonArray elements;
				for (auto const& [id, position] : positions)
				{
					JsonObject entry;
					entry.Insert(L"id", JsonValue::CreateStringValue(winrt::hstring(id)));
					entry.Insert(L"x", JsonValue::CreateNumberValue(position.x));
					entry.Insert(L"y", JsonValue::CreateNumberValue(position.y));
					elements.Append(entry);
				}
				view.Insert(L"elements", elements);
				views.Append(view);
			}
			root.Insert(L"views", views);
			auto const serialized = root.Stringify();
			auto const bytes = EncodeUtf8(std::wstring(serialized.c_str()));
			return platform::CreateNewFile(SidecarPath(modelPath), bytes, error);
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

	void ViewLayout::SetActiveView(std::wstring const& viewId) { m_activeView = viewId; }
	std::wstring const& ViewLayout::ActiveView() const noexcept { return m_activeView; }

	ElementPosition ViewLayout::Position(std::wstring const& elementId, std::size_t order) const
	{
		auto const view = m_views.find(m_activeView);
		if (view != m_views.end())
		{
			auto const found = view->second.find(elementId);
			if (found != view->second.end()) return found->second;
		}
		auto const column = order % 3;
		auto const row = order / 3;
		return { 48.0 + static_cast<double>(column) * 280.0, 48.0 + static_cast<double>(row) * 170.0 };
	}

	void ViewLayout::SetPosition(std::wstring const& elementId, ElementPosition position)
	{
		m_views[m_activeView].insert_or_assign(elementId, position);
	}

	void ViewLayout::RemapElementIds(std::vector<std::pair<std::wstring, std::wstring>> const& idChanges)
	{
		for (auto const& [oldId, newId] : idChanges)
		{
			if (oldId == newId) continue;
			for (auto& [viewId, positions] : m_views)
			{
				auto const position = positions.find(oldId);
				if (position == positions.end()) continue;
				auto const destination = positions.find(newId);
				if (destination != positions.end())
				{
					positions.erase(position);
				}
				else
				{
					auto const value = position->second;
					positions.erase(position);
					positions.emplace(newId, value);
				}
			}
			auto const view = m_views.find(oldId);
			if (view != m_views.end())
			{
				auto const destination = m_views.find(newId);
				if (destination != m_views.end())
				{
					std::swap(view->second, destination->second);
				}
				else
				{
					auto positions = std::move(view->second);
					m_views.erase(view);
					m_views.emplace(newId, std::move(positions));
				}
			}
			if (m_activeView == oldId) m_activeView = newId;
		}
	}

	void ViewLayout::Clear()
	{
		m_views.clear();
		m_activeView.clear();
		m_protectedPath.clear();
	}
}
