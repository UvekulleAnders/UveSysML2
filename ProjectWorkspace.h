#pragma once

#include <filesystem>
#include <string>

namespace uve
{
	struct ProjectWorkspaceMetadata
	{
		int version{ 1 };
		std::wstring name;
		std::wstring mainModel;
		std::wstring viewCompanion;
		std::wstring layout;

		bool Save(std::filesystem::path const& workspaceDirectory,
			std::wstring const& projectName,
			std::filesystem::path const& mainModelPath,
			std::wstring& error);
		bool SaveNew(std::filesystem::path const& workspaceDirectory,
			std::wstring const& projectName,
			std::filesystem::path const& mainModelPath,
			std::wstring& error);
		bool Load(std::filesystem::path const& workspaceDirectory, std::wstring& error);
		std::filesystem::path MainModelPath(std::filesystem::path const& workspaceDirectory) const;
		static std::filesystem::path MetadataPath(std::filesystem::path const& workspaceDirectory);
	};

	bool CreateNewProjectWorkspace(std::filesystem::path const& workspaceDirectory,
		std::wstring const& projectName, std::filesystem::path& mainModelPath, std::wstring& error);
}
