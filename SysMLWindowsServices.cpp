#include "pch.h"
#include "SysMLModel.h"
#include "SysMLPlatform.h"

#include <algorithm>
#include <cwctype>
#include <cstddef>
#include <cstdint>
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

	bool ReplaceUnchangedFile(std::filesystem::path const& path, std::string const& original,
		std::string const& replacement, std::wstring& error)
	{
		struct FileHandle
		{
			HANDLE value{ INVALID_HANDLE_VALUE };
			void Close()
			{
				if (value != INVALID_HANDLE_VALUE)
				{
					CloseHandle(value);
					value = INVALID_HANDLE_VALUE;
				}
			}
			~FileHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
		};
		auto const attributes = GetFileAttributesW(path.c_str());
		if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
		{
			error = L"Cannot safely replace the source file: " + path.wstring();
			return false;
		}
		FileHandle existing{ CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };
		if (existing.value == INVALID_HANDLE_VALUE)
		{
			error = L"Could not lock the source file for saving: " + path.wstring();
			return false;
		}
		std::string current;
		char buffer[8192];
		for (;;)
		{
			DWORD read{};
			if (!ReadFile(existing.value, buffer, sizeof(buffer), &read, nullptr))
			{
				error = L"Could not read the source file before saving: " + path.wstring();
				return false;
			}
			if (!read) break;
			current.append(buffer, read);
		}
		if (current != original)
		{
			error = L"The source file changed outside the application: " + path.wstring();
			return false;
		}
		struct TemporaryFile
		{
			std::filesystem::path path;
			HANDLE handle{ INVALID_HANDLE_VALUE };
			bool renamed{};
			~TemporaryFile()
			{
				if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
				if (!renamed && !path.empty()) DeleteFileW(path.c_str());
			}
		} temporary;
		temporary.path = path.parent_path() / (L".uve-save-" + uve::platform::NewGuid() + L".tmp");
		temporary.handle = CreateFileW(temporary.path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE,
			nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (temporary.handle == INVALID_HANDLE_VALUE)
		{
			temporary.path.clear();
			error = L"Could not create a temporary source file for: " + path.wstring();
			return false;
		}
		std::size_t offset{};
		while (offset < replacement.size())
		{
			auto const chunk = static_cast<DWORD>((std::min)(replacement.size() - offset, std::size_t{ 1048576 }));
			DWORD written{};
			if (!WriteFile(temporary.handle, replacement.data() + offset, chunk, &written, nullptr) || written != chunk)
			{
				error = L"Could not write temporary source file for: " + path.wstring();
				return false;
			}
			offset += written;
		}
		if (!FlushFileBuffers(temporary.handle))
		{
			error = L"Could not flush temporary source file for: " + path.wstring();
			return false;
		}
		CloseHandle(temporary.handle);
		temporary.handle = INVALID_HANDLE_VALUE;
		existing.Close();
		if (!MoveFileExW(temporary.path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			error = L"Could not replace the source file: " + path.wstring() + L" (Windows error " + std::to_wstring(GetLastError()) + L").";
			return false;
		}
		temporary.renamed = true;
		return true;
	}
}

namespace uve::platform
{
	bool CreateNewFile(std::filesystem::path const& path, std::string const& bytes, std::wstring& error)
	{
		HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			error = L"Could not create new file without overwriting existing data: " + path.wstring() +
				L" (Windows error " + std::to_wstring(GetLastError()) + L").";
			return false;
		}
		std::size_t offset{};
		bool success = true;
		while (offset < bytes.size())
		{
			auto const chunk = static_cast<DWORD>((std::min)(bytes.size() - offset, std::size_t{ 1048576 }));
			DWORD written{};
			if (!WriteFile(file, bytes.data() + offset, chunk, &written, nullptr) || written != chunk)
			{
				error = L"Could not write new file: " + path.wstring();
				success = false;
				break;
			}
			offset += written;
		}
		if (success && !FlushFileBuffers(file))
		{
			error = L"Could not flush new file: " + path.wstring();
			success = false;
		}
		CloseHandle(file);
		if (!success && !DeleteFileW(path.c_str()))
			error += L" The incomplete file could not be removed: " + path.wstring();
		return success;
	}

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
			static thread_local std::vector<std::wstring> openPaths;
			auto normalizedPath = std::filesystem::absolute(path).lexically_normal().wstring();
			std::transform(normalizedPath.begin(), normalizedPath.end(), normalizedPath.begin(), towlower);
			if (std::find(openPaths.begin(), openPaths.end(), normalizedPath) != openPaths.end())
			{
				error = L"Cyclic same-directory import: " + path.wstring();
				return false;
			}
			openPaths.push_back(normalizedPath);
			struct PathGuard
			{
				std::vector<std::wstring>& paths;
				~PathGuard() { paths.pop_back(); }
			} guard{ openPaths };
			std::ifstream input(path, std::ios::binary);
			if (!input)
			{
				error = L"Could not open the selected file.";
				return false;
			}
			std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
			auto source = DecodeUtf8(bytes);
			SysMLModel loaded;
			loaded.m_source = std::move(source);
			loaded.m_path = path;
			loaded.m_savedSource = loaded.m_source;
			loaded.m_savedBytes = bytes;
			loaded.m_hasSavedSource = true;
			loaded.Parse();
			for (auto const& entry : loaded.m_imports)
			{
				if (entry.resolved || !entry.wildcard || entry.visibility != L"private" ||
					entry.target.empty() || entry.target.find(L"::") != std::wstring::npos ||
					entry.diagnostic.find(L"Import target not found in the open file:") != 0)
					continue;
				if (std::any_of(loaded.m_importedFiles.begin(), loaded.m_importedFiles.end(),
					[&entry](ImportedFile const& file) { return file.target == entry.target; }))
					continue;
				ImportedFile file;
				file.target = entry.target;
				file.path = path.parent_path() / (entry.target + L".sysml");
				auto resource = std::make_shared<SysMLModel>();
				if (resource->Open(file.path, file.error))
				{
					auto const& diagnostics = resource->Diagnostics();
					auto const invalid = std::find_if(diagnostics.begin(), diagnostics.end(), [](std::wstring const& diagnostic)
					{
						return diagnostic == L"The model contains an unclosed block." ||
							diagnostic == L"Found a closing brace without a matching opening brace." ||
							diagnostic == L"Unsupported or malformed package declaration.";
					});
					if (invalid == diagnostics.end()) file.model = std::move(resource);
					else file.error = *invalid;
				}
				loaded.m_importedFiles.push_back(std::move(file));
			}
			loaded.Parse();
			*this = std::move(loaded);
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
			if (!m_importedFiles.empty() && m_hasSavedSource && path.lexically_normal() != m_path.lexically_normal())
			{
				error = L"Save As for a project with imported files is not supported; no files were saved.";
				return false;
			}
			for (auto& file : m_importedFiles)
			{
				if (!file.model)
				{
					error = L"Cannot save while an imported file is unresolved: " + file.path.wstring() + L". " + file.error;
					return false;
				}
				std::wstring importError;
				if (!file.model->Save(file.path, importError))
				{
					error = L"Could not save an imported file. Earlier project files may already have been saved. " + importError;
					return false;
				}
			}
			auto bytes = EncodeUtf8(m_source);
			if (m_hasSavedSource && path.lexically_normal() == m_path.lexically_normal())
			{
				if (m_source == m_savedSource) return true;
				if (!ReplaceUnchangedFile(path, m_savedBytes, bytes, error)) return false;
				m_savedSource = m_source;
				m_savedBytes = std::move(bytes);
				return true;
			}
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
			m_savedSource = m_source;
			m_savedBytes = std::move(bytes);
			m_hasSavedSource = true;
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

	bool SysMLModel::SaveNew(std::filesystem::path const& path, std::wstring& error)
	{
		try
		{
			auto const bytes = EncodeUtf8(m_source);
			if (!platform::CreateNewFile(path, bytes, error)) return false;
			m_path = path;
			m_savedSource = m_source;
			m_savedBytes = bytes;
			m_hasSavedSource = true;
			return true;
		}
		catch (std::exception const& exception)
		{
			error = winrt::to_hstring(exception.what()).c_str();
			return false;
		}
	}
}
