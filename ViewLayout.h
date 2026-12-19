#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace uve
{
	struct ElementPosition
	{
		double x{};
		double y{};
	};

	class ViewLayout
	{
	public:
		bool Load(std::filesystem::path const& modelPath, std::wstring& error,
			std::vector<std::pair<std::wstring, std::wstring>> const& legacyElementIds = {});
		bool Save(std::filesystem::path const& modelPath, std::wstring& error) const;
		bool SaveNew(std::filesystem::path const& modelPath, std::wstring& error) const;
		void SetActiveView(std::wstring const& viewId);
		std::wstring const& ActiveView() const noexcept;
		ElementPosition Position(std::wstring const& elementId, std::size_t order) const;
		void SetPosition(std::wstring const& elementId, ElementPosition position);
		void RemapElementIds(std::vector<std::pair<std::wstring, std::wstring>> const& idChanges);
		void Clear();

	private:
		std::unordered_map<std::wstring, std::unordered_map<std::wstring, ElementPosition>> m_views;
		std::wstring m_activeView;
		std::filesystem::path m_protectedPath;
	};
}
