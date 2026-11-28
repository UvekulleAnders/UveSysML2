#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace uve
{
	enum class ModelElementKind
	{
		Package,
		PartDefinition,
		PartUsage,
		ActionDefinition,
		ActionUsage,
		ActionParameter,
		ViewpointDefinition,
		ViewDefinition,
		ViewUsage
	};

	enum class ViewpointKind { PartRelationships, ActivityRelationships, StaticStructure, Behaviour };

	struct ViewpointRules
	{
		ViewpointKind kind;
		std::wstring name;
		std::wstring viewDefinition;
		std::vector<ModelElementKind> includedKinds;
		bool includeFlows;
		bool allowPart;
		bool allowActionFlow;
		bool allowActionParameter;
	};

	std::vector<ViewpointRules> const& BuiltinViewpoints();
	ViewpointRules const& RulesFor(ViewpointKind kind);
	bool IncludesElement(ViewpointRules const& rules, ModelElementKind kind);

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

	class SysMLModel
	{
	public:
		void NewModel();
		bool LoadText(std::wstring source);
		bool Open(std::filesystem::path const& path, std::wstring& error);
		bool Save(std::filesystem::path const& path, std::wstring& error);
		bool Save(std::wstring& error);
		bool AddPart();
		bool AddActionFlow();
		bool AddActionParameter(std::wstring const& actionId);
		bool AddPackage(std::wstring const& parentId, std::wstring& error);
		bool AddView(ViewpointKind viewpoint, std::wstring& viewId, std::wstring& error);
		bool SetProperty(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error);

		std::wstring const& Source() const noexcept;
		std::filesystem::path const& Path() const noexcept;
		std::vector<ModelElement> const& Elements() const noexcept;
		std::vector<ModelImport> const& Imports() const noexcept;
		std::vector<ModelView> const& Views() const noexcept;
		std::vector<ModelFlow> const& Flows() const noexcept;
		std::vector<std::wstring> const& Diagnostics() const noexcept;

	private:
		void Parse();
		void InsertIntoPackage(std::wstring const& text);
		std::wstring UniqueName(std::wstring const& prefix, ModelElementKind kind) const;

		std::wstring m_source;
		std::filesystem::path m_path;
		std::size_t m_packageInsertOffset{};
		std::wstring m_rootPackageId;
		std::vector<ModelElement> m_elements;
		std::vector<ModelImport> m_imports;
		std::vector<ModelView> m_views;
		std::vector<ModelFlow> m_flows;
		std::vector<std::wstring> m_diagnostics;
	};
}
