#pragma once

#include "ModelKinds.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace uve
{
	struct ModelView
	{
		std::wstring id;
		std::wstring name;
		ViewpointKind viewpoint;
	};

	enum class ModelPropertyType
	{
		Text,
		Boolean,
		Reference,
		ReadOnly
	};

	struct ModelProperty
	{
		std::wstring key;
		std::wstring label;
		std::wstring value;
		ModelPropertyType type{ ModelPropertyType::ReadOnly };
		bool editable{};
		std::size_t sourceStart{};
		std::size_t sourceEnd{};
	};

	struct ModelElement
	{
		std::wstring id;
		std::wstring name;
		std::wstring qualifiedName;
		std::wstring parentId;
		ModelElementKind kind;
		std::size_t sourceNameStart{};
		std::size_t sourceNameEnd{};
		std::vector<ModelProperty> properties;
		std::wstring visibility{ L"public" };
		bool inherited{};
		std::filesystem::path sourcePath;
	};

	struct ModelImport
	{
		std::wstring ownerId;
		std::wstring declaration;
		std::wstring target;
		std::wstring visibility;
		bool wildcard{};
		bool resolved{};
		std::vector<std::wstring> resolvedIds;
		std::wstring diagnostic;
		std::filesystem::path sourcePath;
		std::vector<std::wstring> resolvedNames;
	};

	struct ModelFlow
	{
		std::wstring id;
		std::wstring name;
		std::wstring fromId;
		std::wstring toId;
		std::wstring kind;
		std::wstring payload;
	};

	struct ModelInterface
	{
		std::wstring id;
		std::wstring fromId;
		std::wstring toId;
	};

	class SysMLModel
	{
	public:
		void NewModel();
		bool LoadText(std::wstring source);
		bool Open(std::filesystem::path const& path, std::wstring& error);
		bool Save(std::filesystem::path const& path, std::wstring& error);
		bool SaveNew(std::filesystem::path const& path, std::wstring& error);
		bool Save(std::wstring& error);
		bool AddNamespaceImport(std::wstring const& packageName, std::wstring& error);
		bool AddPart();
		bool AddActionFlow();
		bool AddToPackage(std::wstring const& ownerId, bool actionFlow, std::wstring& error);
		bool AddActionParameter(std::wstring const& actionId);
		bool AddPackage(std::wstring const& parentId, std::wstring& error);
		bool CreatePort(std::wstring const& ownerId, std::wstring& error);
		bool AddInterface(std::wstring const& fromId, std::wstring const& toId, std::wstring& error);
		bool MoveElement(std::wstring const& elementId, std::wstring const& ownerId, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error);
		bool InstantiateDefinition(std::wstring const& definitionId, std::wstring& createdId, std::wstring& error);
		bool InstantiatePortDefinition(std::wstring const& definitionId, std::wstring const& ownerId, std::wstring& createdId, std::wstring& error);
		bool AddView(ViewpointKind viewpoint, std::wstring& viewId, std::wstring& error);
		bool AddView(std::wstring const& packageId, std::wstring const& name, ViewpointKind viewpoint, std::wstring& viewId, std::wstring& error);
		bool EnsurePackagePath(std::wstring const& qualifiedPackageName, std::wstring& packageId, std::wstring& error);
		bool SetProperty(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error);

		std::wstring const& Source() const noexcept;
		std::filesystem::path const& Path() const noexcept;
		std::vector<ModelElement> const& Elements() const noexcept;
		std::vector<ModelImport> const& Imports() const noexcept;
		std::vector<ModelView> const& Views() const noexcept;
		std::vector<ModelFlow> const& Flows() const noexcept;
		std::vector<ModelInterface> const& Interfaces() const noexcept;
		std::vector<std::wstring> const& Diagnostics() const noexcept;

	private:
		struct ImportedFile
		{
			std::wstring target;
			std::filesystem::path path;
			std::shared_ptr<SysMLModel> model;
			std::wstring error;
		};

		void Parse();
		void FindElementOwners(std::wstring const& id, std::vector<SysMLModel*>& owners);
		SysMLModel* FindMutableOwner(std::wstring const& id, std::wstring& error);
		void InsertIntoPackage(std::wstring const& text);
		bool InsertOwnedElement(std::wstring const& ownerId, ModelElementKind kind, std::wstring const& declaration, std::wstring const& name, std::wstring& error);
		std::wstring UniqueName(std::wstring const& prefix, ModelElementKind kind) const;

		std::wstring m_source;
		std::filesystem::path m_path;
		std::size_t m_packageInsertOffset{};
		std::wstring m_rootPackageId;
		std::vector<ModelElement> m_elements;
		std::vector<ModelImport> m_imports;
		std::vector<ModelView> m_views;
		std::vector<ModelFlow> m_flows;
		std::vector<ModelInterface> m_interfaces;
		std::vector<std::wstring> m_diagnostics;
		std::vector<ImportedFile> m_importedFiles;
		std::wstring m_savedSource;
		std::string m_savedBytes;
		bool m_hasSavedSource{};
	};
}
