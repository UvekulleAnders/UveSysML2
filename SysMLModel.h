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
		ActionParameter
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
		bool SetProperty(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error);

		std::wstring const& Source() const noexcept;
		std::filesystem::path const& Path() const noexcept;
		std::vector<ModelElement> const& Elements() const noexcept;
		std::vector<ModelFlow> const& Flows() const noexcept;
		std::vector<std::wstring> const& Diagnostics() const noexcept;

	private:
		void Parse();
		void InsertIntoPackage(std::wstring const& text);
		std::wstring UniqueName(std::wstring const& prefix, ModelElementKind kind) const;

		std::wstring m_source;
		std::filesystem::path m_path;
		std::size_t m_packageInsertOffset{};
		std::vector<ModelElement> m_elements;
		std::vector<ModelFlow> m_flows;
		std::vector<std::wstring> m_diagnostics;
	};
}
