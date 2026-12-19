#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace uve
{
	struct RecentProject
	{
		std::wstring name;
		std::filesystem::path location;
	};

	class RecentProjects
	{
	public:
		static std::filesystem::path DefaultPath();

		void Add(std::wstring const& name, std::filesystem::path const& location);
		bool Load(std::filesystem::path const& path, std::wstring& error);
		bool Save(std::filesystem::path const& path, std::wstring& error) const;
		std::vector<RecentProject> const& Items() const noexcept;

	private:
		std::vector<RecentProject> m_items;
	};
}
