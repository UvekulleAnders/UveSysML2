#include "pch.h"
#include "ProjectWorkspace.h"
#include "SysMLModel.h"
#include "SysMLPlatform.h"
#include "ViewLayout.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <sstream>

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
			default: if (ch >= 0x20) result.push_back(static_cast<char>(ch));
			}
		}
		return result;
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
		value = Utf8ToWide(unescaped);
		return true;
	}
}

namespace uve
{
	std::filesystem::path ProjectWorkspaceMetadata::MetadataPath(std::filesystem::path const& workspaceDirectory)
	{
		return workspaceDirectory / L".uveproject.json";
	}

	bool ProjectWorkspaceMetadata::Save(std::filesystem::path const& workspaceDirectory,
		std::wstring const& projectName,
		std::filesystem::path const& mainModelPath,
		std::wstring& error)
	{
		std::error_code fsError;
		std::filesystem::create_directories(workspaceDirectory, fsError);
		if (fsError)
		{
			error = L"Could not create the project workspace.";
			return false;
		}
		name = projectName;
		mainModel = mainModelPath.filename().wstring();
		viewCompanion = L"ViewsAndViewpoints.sysml";
		auto layoutPath = mainModelPath;
		layoutPath.replace_extension(L".uveviews.json");
		layout = layoutPath.filename().wstring();

		std::ofstream output(MetadataPath(workspaceDirectory), std::ios::binary | std::ios::trunc);
		if (!output)
		{
			error = L"Could not create project workspace metadata.";
			return false;
		}
		output << "{\"version\":1"
			<< ",\"name\":\"" << JsonEscape(name)
			<< "\",\"mainModel\":\"" << JsonEscape(mainModel)
			<< "\",\"viewCompanion\":\"" << JsonEscape(viewCompanion)
			<< "\",\"layout\":\"" << JsonEscape(layout)
			<< "\"}";
		if (!output)
		{
			error = L"Writing project workspace metadata failed.";
			return false;
		}
		return true;
	}

	bool ProjectWorkspaceMetadata::SaveNew(std::filesystem::path const& workspaceDirectory,
		std::wstring const& projectName,
		std::filesystem::path const& mainModelPath,
		std::wstring& error)
	{
		name = projectName;
		mainModel = mainModelPath.filename().wstring();
		viewCompanion = L"ViewsAndViewpoints.sysml";
		auto layoutPath = mainModelPath;
		layoutPath.replace_extension(L".uveviews.json");
		layout = layoutPath.filename().wstring();
		std::ostringstream json;
		json << "{\"version\":1"
			<< ",\"name\":\"" << JsonEscape(name)
			<< "\",\"mainModel\":\"" << JsonEscape(mainModel)
			<< "\",\"viewCompanion\":\"" << JsonEscape(viewCompanion)
			<< "\",\"layout\":\"" << JsonEscape(layout)
			<< "\"}";
		return platform::CreateNewFile(MetadataPath(workspaceDirectory), json.str(), error);
	}

	bool ProjectWorkspaceMetadata::Load(std::filesystem::path const& workspaceDirectory, std::wstring& error)
	{
		std::ifstream input(MetadataPath(workspaceDirectory), std::ios::binary);
		if (!input)
		{
			error = L"Could not read project workspace metadata.";
			return false;
		}
		std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
		if (!FindString(json, "name", name) ||
			!FindString(json, "mainModel", mainModel) ||
			!FindString(json, "viewCompanion", viewCompanion) ||
			!FindString(json, "layout", layout))
		{
			error = L"The project workspace metadata is incomplete.";
			return false;
		}
		return true;
	}

	std::filesystem::path ProjectWorkspaceMetadata::MainModelPath(std::filesystem::path const& workspaceDirectory) const
	{
		return workspaceDirectory / mainModel;
	}

	bool CreateNewProjectWorkspace(std::filesystem::path const& workspaceDirectory,
		std::wstring const& projectName, std::filesystem::path& mainModelPath, std::wstring& error)
	{
		error.clear();
		mainModelPath.clear();
		if (workspaceDirectory.filename().empty() || projectName.empty())
		{
			error = L"A project directory and name are required.";
			return false;
		}
		auto const mainName = workspaceDirectory.filename().wstring() + L".sysml";
		auto normalizedMainName = mainName;
		std::transform(normalizedMainName.begin(), normalizedMainName.end(), normalizedMainName.begin(), towlower);
		if (normalizedMainName == L"structure.sysml" || normalizedMainName == L"viewsandviewpoints.sysml")
		{
			error = L"The project name conflicts with a required Structure.sysml or ViewsAndViewpoints.sysml file.";
			return false;
		}
		std::error_code fsError;
		bool createdDirectory = false;
		auto const destinationExists = std::filesystem::exists(workspaceDirectory, fsError);
		if (fsError)
		{
			error = L"Could not inspect project destination: " + workspaceDirectory.wstring();
			return false;
		}
		if (destinationExists)
		{
			auto const attributes = GetFileAttributesW(workspaceDirectory.c_str());
			if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
				(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
			{
				error = L"The project destination exists and is not a directory: " + workspaceDirectory.wstring();
				return false;
			}
			auto const empty = std::filesystem::is_empty(workspaceDirectory, fsError);
			if (fsError)
			{
				error = L"Could not inspect project destination: " + workspaceDirectory.wstring();
				error += L" (system error " + std::to_wstring(fsError.value()) + L").";
				return false;
			}
			if (!empty)
			{
				error = L"The project destination must be empty: " + workspaceDirectory.wstring();
				return false;
			}
		}
		else
		{
			if (!std::filesystem::create_directory(workspaceDirectory, fsError))
			{
				error = L"Could not create project destination: " + workspaceDirectory.wstring();
				if (fsError) error += L" (system error " + std::to_wstring(fsError.value()) + L").";
				return false;
			}
			createdDirectory = true;
		}

		auto const projectFile = workspaceDirectory / mainName;
		auto const structureFile = workspaceDirectory / L"Structure.sysml";
		auto const viewsFile = workspaceDirectory / L"ViewsAndViewpoints.sysml";
		auto const layoutFile = [&projectFile]
		{
			auto path = projectFile;
			path.replace_extension(L".uveviews.json");
			return path;
		}();
		std::vector<std::filesystem::path> createdFiles;
		auto rollback = [&]
		{
			for (auto it = createdFiles.rbegin(); it != createdFiles.rend(); ++it)
			{
				std::error_code cleanupError;
				if (!std::filesystem::remove(*it, cleanupError) || cleanupError)
					error += L" Could not remove incomplete project file: " + it->wstring();
			}
			if (createdDirectory)
			{
				std::error_code cleanupError;
				if (!std::filesystem::remove(workspaceDirectory, cleanupError) || cleanupError)
					error += L" The newly created project directory could not be removed: " + workspaceDirectory.wstring();
			}
		};
		auto saveModel = [&](SysMLModel& model, std::filesystem::path const& path)
		{
			if (!model.SaveNew(path, error)) return false;
			createdFiles.push_back(path);
			return true;
		};
		auto fail = [&]
		{
			if (error.empty()) error = L"New project creation failed before any files were created.";
			rollback();
			return false;
		};

		SysMLModel project, structure, views;
		project.NewModel();
		structure.NewModel();
		views.NewModel();
		std::wstring viewId;
		auto const viewsRoot = views.Elements().front().id;
		if (!views.AddView(viewsRoot, L"StructureView", ViewpointKind::StaticStructure, viewId, error))
			return fail();
		std::vector<std::pair<std::wstring, std::wstring>> idChanges;
		if (!structure.SetProperty(structure.Elements().front().id, L"name", L"Structure", idChanges, error) ||
			!views.SetProperty(views.Elements().front().id, L"name", L"ViewsAndViewpoints", idChanges, error) ||
			!project.AddNamespaceImport(L"ViewsAndViewpoints", error) ||
			!views.AddNamespaceImport(L"Structure", error))
			return fail();
		if (views.Views().empty())
		{
			error = L"The generated views file contains no structure view.";
			return fail();
		}
		viewId = views.Views().front().id;

		if (!saveModel(project, projectFile) ||
			!saveModel(structure, structureFile) ||
			!saveModel(views, viewsFile))
			return fail();
		ViewLayout layout;
		layout.SetActiveView(viewId);
		if (!layout.SaveNew(projectFile, error))
			return fail();
		createdFiles.push_back(layoutFile);
		ProjectWorkspaceMetadata metadata;
		if (!metadata.SaveNew(workspaceDirectory, projectName, projectFile, error))
			return fail();
		createdFiles.push_back(ProjectWorkspaceMetadata::MetadataPath(workspaceDirectory));
		mainModelPath = projectFile;
		return true;
	}
}
