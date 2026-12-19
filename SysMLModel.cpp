#include "SysMLModel.h"
#include "SysMLPlatform.h"
#include "ViewpointRules.h"

#include <algorithm>
#include <cwctype>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace
{
	struct Token
	{
		std::wstring text;
		std::size_t begin{};
		std::size_t end{};
	};

	struct Scope
	{
		std::size_t open{};
		std::size_t close{};
		std::wstring name;
		std::wstring id;
		std::wstring qualifiedName;
	};

	std::vector<Token> Tokenize(std::wstring const& source)
	{
		std::vector<Token> result;
		for (std::size_t i = 0; i < source.size();)
		{
			if (iswspace(source[i]))
			{
				++i;
				continue;
			}
			if (source[i] == L'/' && i + 1 < source.size() && source[i + 1] == L'/')
			{
				i += 2;
				while (i < source.size() && source[i] != L'\n') ++i;
				continue;
			}
			if (source[i] == L'/' && i + 1 < source.size() && source[i + 1] == L'*')
			{
				i += 2;
				while (i + 1 < source.size() && !(source[i] == L'*' && source[i + 1] == L'/')) ++i;
				i = (std::min)(source.size(), i + 2);
				continue;
			}
			if (source[i] == L'"')
			{
				++i;
				while (i < source.size())
				{
					if (source[i] == L'\\' && i + 1 < source.size())
					{
						i += 2;
					}
					else if (source[i++] == L'"')
					{
						break;
					}
				}
				continue;
			}
			if (source[i] == L'\'')
			{
				auto const begin = i++;
				std::wstring value;
				while (i < source.size() && source[i] != L'\'') value.push_back(source[i++]);
				if (i < source.size()) ++i;
				result.push_back({ std::move(value), begin, i });
				continue;
			}
			if (iswalpha(source[i]) || source[i] == L'_')
			{
				auto const begin = i++;
				while (i < source.size() && (iswalnum(source[i]) || source[i] == L'_')) ++i;
				result.push_back({ source.substr(begin, i - begin), begin, i });
				continue;
			}
			result.push_back({ source.substr(i, 1), i, i + 1 });
			++i;
		}
		return result;
	}

	std::wstring KindName(uve::ModelElementKind kind)
	{
		switch (kind)
		{
		case uve::ModelElementKind::Package: return L"package";
		case uve::ModelElementKind::PartDefinition: return L"part-definition";
		case uve::ModelElementKind::PartUsage: return L"part";
		case uve::ModelElementKind::ActionDefinition: return L"action-definition";
		case uve::ModelElementKind::ActionUsage: return L"action";
		case uve::ModelElementKind::ActionParameter: return L"action-parameter";
		case uve::ModelElementKind::PortDefinition: return L"port-definition";
		case uve::ModelElementKind::PortUsage: return L"port";
		case uve::ModelElementKind::InterfaceDefinition: return L"interface-definition";
		case uve::ModelElementKind::InterfaceUsage: return L"interface";
		case uve::ModelElementKind::RequirementDefinition: return L"requirement-definition";
		case uve::ModelElementKind::RequirementUsage: return L"requirement";
		case uve::ModelElementKind::ViewpointDefinition: return L"viewpoint-definition";
		case uve::ModelElementKind::ViewDefinition: return L"view-definition";
		case uve::ModelElementKind::ViewUsage: return L"view";
		}
		return L"element";
	}

	std::wstring ElementId(uve::ModelElementKind kind, std::wstring const& qualifiedName)
	{
		return KindName(kind) + L":" + qualifiedName;
	}

	std::wstring const& IdentityDefinition()
	{
		static std::wstring const definition = L"metadata def UveElementIdentity { attribute uniqueID : String; }\n";
		return definition;
	}

	bool EnsureIdentityDefinition(std::wstring& source)
	{
		auto const tokens = Tokenize(source);
		auto const found = std::find_if(tokens.begin(), tokens.end(), [](Token const& token) { return token.text == L"UveElementIdentity"; });
		if (found != tokens.end())
		{
			if (source.compare(0, IdentityDefinition().size(), IdentityDefinition()) != 0) return false;
			for (auto token = found + 1; token != tokens.end(); ++token)
				if (token->text == L"UveElementIdentity" && (token == tokens.begin() || (token - 1)->text != L"@"))
					return false;
			return true;
		}
		source.insert(0, IdentityDefinition());
		return true;
	}

	std::wstring UniqueIdAttribute(std::wstring const& source, std::vector<std::wstring>& allocated)
	{
		std::wstring id;
		do
		{
			id = uve::platform::NewGuid();
		} while (std::find(allocated.begin(), allocated.end(), id) != allocated.end() ||
			std::search(source.begin(), source.end(), id.begin(), id.end(),
				[](wchar_t a, wchar_t b) { return towlower(a) == towlower(b); }) != source.end());
		allocated.push_back(id);
		return L"@UveElementIdentity { uniqueID = \"" + id + L"\"; }";
	}

	bool IsGuid(std::wstring const& value)
	{
		if (value.size() != 36) return false;
		for (std::size_t i = 0; i < value.size(); ++i)
		{
			if (i == 8 || i == 13 || i == 18 || i == 23)
			{
				if (value[i] != L'-') return false;
			}
			else if (!iswxdigit(value[i]) || value[i] > 127) return false;
		}
		return true;
	}

	bool HasUniqueId(uve::ModelElementKind kind)
	{
		switch (kind)
		{
		case uve::ModelElementKind::Package:
		case uve::ModelElementKind::PartDefinition:
		case uve::ModelElementKind::PartUsage:
		case uve::ModelElementKind::ActionDefinition:
		case uve::ModelElementKind::ActionUsage:
		case uve::ModelElementKind::PortDefinition:
		case uve::ModelElementKind::PortUsage:
		case uve::ModelElementKind::InterfaceDefinition:
		case uve::ModelElementKind::InterfaceUsage: return true;
		default: return false;
		}
	}

	bool IsBuiltinLibrary(std::wstring const& source, uve::ModelElement const& element)
	{
		auto const& library = uve::ViewpointLibrary();
		if (element.kind != uve::ModelElementKind::Package || element.name != L"UveViewpoints" || element.sourceNameStart < 8) return false;
		auto const start = element.sourceNameStart - 8;
		if (source.compare(start, library.size(), library) == 0) return true;
		auto const prefix = std::wstring(L"package UveViewpoints {\n        @UveElementIdentity { uniqueID = \"");
		if (source.compare(start, prefix.size(), prefix) != 0) return false;
		auto const idStart = start + prefix.size();
		if (idStart + 36 > source.size() || !IsGuid(source.substr(idStart, 36))) return false;
		auto const suffixStart = idStart + 36;
		auto const attributeEnd = std::wstring(L"\"; }\n");
		if (source.compare(suffixStart, attributeEnd.size(), attributeEnd) != 0) return false;
		auto const libraryBody = library.find(L'\n') + 1;
		return source.compare(suffixStart + attributeEnd.size(), library.size() - libraryBody,
			library, libraryBody, std::wstring::npos) == 0;
	}

	bool IsSimpleName(std::wstring const& value)
	{
		if (value.empty() || (!iswalpha(value.front()) && value.front() != L'_')) return false;
		return std::all_of(value.begin() + 1, value.end(), [](wchar_t character)
		{
			return iswalnum(character) || character == L'_';
		});
	}

	std::wstring DocumentationText(std::wstring const& source, std::vector<Token> const& tokens,
		std::size_t bodyStart, std::size_t bodyEnd)
	{
		for (auto index = bodyStart + 1; index < bodyEnd; ++index)
		{
			if (tokens[index].text != L"doc") continue;
			auto const commentStart = source.find(L"/*", tokens[index].end);
			if (commentStart == std::wstring::npos || commentStart >= tokens[bodyEnd].begin) return {};
			auto const commentEnd = source.find(L"*/", commentStart + 2);
			if (commentEnd == std::wstring::npos || commentEnd > tokens[bodyEnd].begin) return {};
			auto text = source.substr(commentStart + 2, commentEnd - commentStart - 2);
			while (!text.empty() && iswspace(text.front())) text.erase(text.begin());
			while (!text.empty() && iswspace(text.back())) text.pop_back();
			return text;
		}
		return {};
	}

	std::wstring VisibilityBefore(std::vector<Token> const& tokens, std::size_t keywordIndex)
	{
		while (keywordIndex > 0 && tokens[keywordIndex - 1].text == L"abstract") --keywordIndex;
		if (keywordIndex > 0 && (tokens[keywordIndex - 1].text == L"private" || tokens[keywordIndex - 1].text == L"protected"))
			return tokens[keywordIndex - 1].text;
		return L"public";
	}

	bool IsQualifiedName(std::wstring const& value)
	{
		std::size_t start{};
		while (start < value.size())
		{
			auto const separator = value.find(L"::", start);
			auto const end = separator == std::wstring::npos ? value.size() : separator;
			if (!IsSimpleName(value.substr(start, end - start))) return false;
			if (separator == std::wstring::npos) return true;
			start = separator + 2;
		}
		return false;
	}

	std::wstring DefinitionForUsage(std::wstring const& source, std::vector<uve::ModelElement> const& elements, uve::ModelElement const& usage)
	{
		if (usage.kind != uve::ModelElementKind::PartUsage && usage.kind != uve::ModelElementKind::ActionUsage) return {};
		auto const tokens = Tokenize(source);
		auto token = std::find_if(tokens.begin(), tokens.end(), [&usage](Token const& candidate) { return candidate.begin == usage.sourceNameStart; });
		if (token == tokens.end() || token + 2 >= tokens.end() || (token + 1)->text != L":") return {};
		token += 2;
		if (!IsSimpleName(token->text)) return {};
		std::wstring type = token->text;
		while (token + 3 < tokens.end() && (token + 1)->text == L":" && (token + 2)->text == L":")
		{
			if (!IsSimpleName((token + 3)->text)) return {};
			type += L"." + (token + 3)->text;
			token += 3;
		}
		auto context = usage.parentId;
		auto const expected = usage.kind == uve::ModelElementKind::PartUsage ? uve::ModelElementKind::PartDefinition : uve::ModelElementKind::ActionDefinition;
		for (;;)
		{
			auto const parent = std::find_if(elements.begin(), elements.end(), [&context](uve::ModelElement const& element) { return element.id == context; });
			auto const qualified = parent == elements.end() ? type : parent->qualifiedName + L"." + type;
			auto const definition = std::find_if(elements.begin(), elements.end(), [&qualified, expected](uve::ModelElement const& element)
				{ return element.kind == expected && element.qualifiedName == qualified; });
			if (definition != elements.end()) return definition->id;
			if (parent == elements.end()) return {};
			context = parent->parentId;
		}
	}

}

namespace uve
{
	void SysMLModel::NewModel()
	{
		m_path.clear();
		m_importedFiles.clear();
		m_savedSource.clear();
		m_savedBytes.clear();
		m_hasSavedSource = false;
		std::vector<std::wstring> allocated;
		m_source = IdentityDefinition() + L"package UveSysML2 {\n    " + UniqueIdAttribute(L"", allocated) + L"\n}\n";
		Parse();
	}

	bool SysMLModel::AddNamespaceImport(std::wstring const& packageName, std::wstring& error)
	{
		if (!IsSimpleName(packageName))
		{
			error = L"Imported package names must be simple SysML identifiers.";
			return false;
		}
		if (std::any_of(m_imports.begin(), m_imports.end(), [&packageName](ModelImport const& entry)
			{ return entry.target == packageName && entry.wildcard && entry.visibility == L"private"; }))
			return true;
		auto const root = std::find_if(m_elements.begin(), m_elements.end(), [](ModelElement const& element)
			{ return element.kind == ModelElementKind::Package && element.parentId.empty(); });
		if (root == m_elements.end())
		{
			error = L"A root package is required before adding an import.";
			return false;
		}
		auto const before = m_source;
		auto const packageId = root->id;
		auto const package = std::find_if(m_elements.begin(), m_elements.end(), [&packageId](ModelElement const& element)
			{ return element.id == packageId; });
		if (package == m_elements.end())
		{
			error = L"Could not locate the root package for the import.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		auto const name = std::find_if(tokens.begin(), tokens.end(), [&package](Token const& token)
			{ return token.begin == package->sourceNameStart; });
		if (name == tokens.end())
		{
			error = L"Could not locate the root package source.";
			return false;
		}
		auto open = name + 1;
		while (open != tokens.end() && open->text != L"{" && open->text != L";" && open->text != L"}") ++open;
		if (open == tokens.end() || open->text != L"{")
		{
			error = L"The root package has no editable body.";
			return false;
		}
		std::size_t depth{};
		auto close = open;
		for (; close != tokens.end(); ++close)
		{
			if (close->text == L"{") ++depth;
			else if (close->text == L"}" && --depth == 0) break;
		}
		if (close == tokens.end())
		{
			error = L"The root package is unclosed.";
			return false;
		}
		m_source.insert(close->begin, L"\n    private import " + packageName + L"::*;\n");
		Parse();
		auto const added = std::any_of(m_imports.begin(), m_imports.end(), [&packageName](ModelImport const& entry)
			{ return entry.target == packageName && entry.wildcard && entry.visibility == L"private"; });
		if (!added)
		{
			m_source = before;
			Parse();
			error = L"The import could not be parsed.";
			return false;
		}
		return true;
	}

	bool SysMLModel::LoadText(std::wstring source)
	{
		m_path.clear();
		m_importedFiles.clear();
		m_savedSource.clear();
		m_savedBytes.clear();
		m_hasSavedSource = false;
		m_source = std::move(source);
		Parse();
		return true;
	}

	bool SysMLModel::AddView(ViewpointKind viewpoint, std::wstring& viewId, std::wstring& error)
	{
		auto name = std::wstring(L"View_1");
		for (std::size_t n = 2; std::any_of(m_views.begin(), m_views.end(), [&name](ModelView const& view) { return view.name == name; }); ++n)
			name = L"View_" + std::to_wstring(n);
		return AddView(m_rootPackageId, name, viewpoint, viewId, error);
	}

	bool SysMLModel::AddView(std::wstring const& packageId, std::wstring const& name, ViewpointKind viewpoint, std::wstring& viewId, std::wstring& error)
	{
		viewId.clear();
		if (!IsSimpleName(name))
		{
			error = L"View names must be simple SysML identifiers (letters, digits, or underscores).";
			return false;
		}
		auto const package = std::find_if(m_elements.begin(), m_elements.end(), [&packageId](ModelElement const& element)
			{ return element.id == packageId && element.kind == ModelElementKind::Package; });
		if (package == m_elements.end() || IsBuiltinLibrary(m_source, *package))
		{
			error = L"Select an editable package to add the view to.";
			return false;
		}
		if (std::any_of(m_elements.begin(), m_elements.end(), [&packageId, &name](ModelElement const& element)
			{ return element.parentId == packageId && element.name == name; }))
		{
			error = L"An element with that name already exists in the selected package.";
			return false;
		}
		auto const& definitions = ViewDefinitions();
		auto const definition = std::find_if(definitions.begin(), definitions.end(), [viewpoint](ViewDefinition const& entry)
			{ return entry.kind == viewpoint; });
		if (definition == definitions.end()) throw std::invalid_argument("Unknown viewpoint.");
		if (m_packageInsertOffset == std::wstring::npos)
		{
			error = L"A root package with a complete body is required to create a view.";
			return false;
		}
		auto const libraryCount = std::count_if(m_elements.begin(), m_elements.end(), [](ModelElement const& element)
			{ return element.kind == ModelElementKind::Package && element.name == L"UveViewpoints"; });
		bool const hasLibrary = std::any_of(m_elements.begin(), m_elements.end(), [this](ModelElement const& element)
			{ return element.parentId == m_rootPackageId && IsBuiltinLibrary(m_source, element); });
		if ((!hasLibrary && libraryCount != 0) || libraryCount > 1)
		{
			error = L"An existing UveViewpoints package conflicts with the built-in viewpoint definitions.";
			return false;
		}
		auto const previous = m_source;
		auto identityCheck = m_source;
		if (!hasLibrary && !EnsureIdentityDefinition(identityCheck))
		{
			error = L"UveElementIdentity conflicts with the identity metadata definition.";
			return false;
		}
		if (!hasLibrary)
		{
			auto text = ViewpointLibrary();
			std::vector<std::wstring> allocated;
			text.insert(text.find(L'\n') + 1, L"        " + UniqueIdAttribute(m_source, allocated) + L"\n");
			InsertIntoPackage(text);
			if (m_source.compare(0, IdentityDefinition().size(), IdentityDefinition()) != 0)
				m_source.insert(0, IdentityDefinition());
			Parse();
		}
		auto const currentPackage = std::find_if(m_elements.begin(), m_elements.end(), [&packageId](ModelElement const& element)
			{ return element.id == packageId && element.kind == ModelElementKind::Package; });
		if (currentPackage == m_elements.end())
		{
			m_source = previous;
			Parse();
			error = L"Could not locate the selected package.";
			return false;
		}
		auto const packageTokens = Tokenize(m_source);
		auto const packageName = std::find_if(packageTokens.begin(), packageTokens.end(), [&currentPackage](Token const& token) { return token.begin == currentPackage->sourceNameStart; });
		if (packageName == packageTokens.end())
		{
			error = L"Could not locate the selected package.";
			return false;
		}
		auto open = std::find_if(packageName + 1, packageTokens.end(), [](Token const& token) { return token.text == L"{" || token.text == L";" || token.text == L"}"; });
		if (open == packageTokens.end() || open->text != L"{")
		{
			error = L"The selected package must have a body before a view can be added.";
			return false;
		}
		std::size_t depth{};
		auto close = open;
		for (; close != packageTokens.end(); ++close)
		{
			if (close->text == L"{") ++depth;
			else if (close->text == L"}" && --depth == 0) break;
		}
		if (close == packageTokens.end())
		{
			error = L"The selected package has an unclosed body.";
			return false;
		}
		auto insertion = L"\n        view " + name + L" : UveViewpoints::" + definition->name + L";\n";
		m_source.insert(close->begin, insertion);
		Parse();
		auto const created = std::find_if(m_views.begin(), m_views.end(), [&name, viewpoint](ModelView const& view)
			{ return view.name == name && view.viewpoint == viewpoint; });
		if (created == m_views.end())
		{
			m_source = previous;
			Parse();
			error = L"The created view could not be parsed; the model was not changed.";
			return false;
		}
		viewId = created->id;
		return true;
	}

	bool SysMLModel::EnsurePackagePath(std::wstring const& qualifiedPackageName, std::wstring& packageId, std::wstring& error)
	{
		packageId.clear();
		auto const separator = qualifiedPackageName.find(L'.');
		auto const rootName = qualifiedPackageName.substr(0, separator);
		auto root = std::find_if(m_elements.begin(), m_elements.end(), [&rootName](ModelElement const& element)
			{ return element.kind == ModelElementKind::Package && element.parentId.empty() && element.name == rootName; });
		if (root == m_elements.end() && !m_rootPackageId.empty())
			root = std::find_if(m_elements.begin(), m_elements.end(), [this, &rootName](ModelElement const& element)
				{ return element.kind == ModelElementKind::Package && element.parentId == m_rootPackageId && element.name == rootName; });
		if (root == m_elements.end())
		{
			auto const existingRoot = std::find_if(m_elements.begin(), m_elements.end(), [](ModelElement const& element)
				{ return element.kind == ModelElementKind::Package && element.parentId.empty(); });
			if (existingRoot != m_elements.end())
			{
				auto const existingRootId = existingRoot->id;
				auto const hasContent = std::any_of(m_elements.begin(), m_elements.end(), [&existingRootId](ModelElement const& element)
					{ return element.parentId == existingRootId; });
				std::wstring desiredParent;
				if (hasContent)
				{
					std::vector<std::wstring> previousIds;
					for (auto const& element : m_elements) previousIds.push_back(element.id);
					if (!AddPackage(existingRootId, error)) return false;
					auto const generated = std::find_if(m_elements.begin(), m_elements.end(), [&existingRootId, &previousIds](ModelElement const& element)
						{ return element.kind == ModelElementKind::Package && element.parentId == existingRootId &&
							std::find(previousIds.begin(), previousIds.end(), element.id) == previousIds.end(); });
					if (generated == m_elements.end())
					{
						error = L"Could not create the package path under the existing root.";
						return false;
					}
					std::vector<std::pair<std::wstring, std::wstring>> changes;
					if (!SetProperty(generated->id, L"name", rootName, changes, error)) return false;
					desiredParent = existingRootId;
				}
				else
				{
					std::vector<std::pair<std::wstring, std::wstring>> changes;
					if (!SetProperty(existingRootId, L"name", rootName, changes, error)) return false;
				}
				root = std::find_if(m_elements.begin(), m_elements.end(), [&rootName](ModelElement const& element)
					{ return element.kind == ModelElementKind::Package && element.name == rootName; });
				if (root != m_elements.end() && root->parentId != desiredParent) root = m_elements.end();
			}
			else
			{
				error = L"A root package is required to mirror package paths.";
				return false;
			}
		}
		if (root == m_elements.end()) return false;
		packageId = root->id;
		if (separator == std::wstring::npos) return true;
		std::size_t start = separator + 1;
		while (start < qualifiedPackageName.size())
		{
			auto const end = qualifiedPackageName.find(L'.', start);
			auto const name = qualifiedPackageName.substr(start, end == std::wstring::npos ? std::wstring::npos : end - start);
			auto child = std::find_if(m_elements.begin(), m_elements.end(), [&packageId, &name](ModelElement const& element)
				{ return element.kind == ModelElementKind::Package && element.parentId == packageId && element.name == name; });
			if (child == m_elements.end())
			{
				std::vector<std::wstring> previousIds;
				for (auto const& element : m_elements) previousIds.push_back(element.id);
				if (!AddPackage(packageId, error)) return false;
				auto generated = std::find_if(m_elements.begin(), m_elements.end(), [&packageId, &previousIds](ModelElement const& element)
					{ return element.kind == ModelElementKind::Package && element.parentId == packageId &&
						std::find(previousIds.begin(), previousIds.end(), element.id) == previousIds.end(); });
				if (generated == m_elements.end())
				{
					error = L"Could not create a mirrored package.";
					return false;
				}
				std::vector<std::pair<std::wstring, std::wstring>> changes;
				if (!SetProperty(generated->id, L"name", name, changes, error)) return false;
				child = std::find_if(m_elements.begin(), m_elements.end(), [&packageId, &name](ModelElement const& element)
					{ return element.kind == ModelElementKind::Package && element.parentId == packageId && element.name == name; });
			}
			if (child == m_elements.end()) return false;
			packageId = child->id;
			if (end == std::wstring::npos) break;
			start = end + 1;
		}
		return true;
	}

	bool SysMLModel::AddPackage(std::wstring const& parentId, std::wstring& error)
	{
		auto const mutableOwner = FindMutableOwner(parentId, error);
		if (!error.empty()) return false;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->AddPackage(parentId, error);
			if (result) Parse();
			return result;
		}
		auto identityCheck = m_source;
		if (!EnsureIdentityDefinition(identityCheck))
		{
			error = L"UveElementIdentity conflicts with the identity metadata definition.";
			return false;
		}
		auto const parent = std::find_if(m_elements.begin(), m_elements.end(), [&parentId](ModelElement const& element)
		{
			return element.id == parentId && element.kind == ModelElementKind::Package;
		});
		if (parent == m_elements.end())
		{
			error = L"Select a package before adding a nested package.";
			return false;
		}
		if (IsBuiltinLibrary(m_source, *parent))
		{
			error = L"The built-in viewpoint definitions cannot be edited through the toolbox.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		auto const name = std::find_if(tokens.begin(), tokens.end(), [&parent](Token const& token) { return token.begin == parent->sourceNameStart; });
		if (name == tokens.end() || name + 1 == tokens.end())
		{
			error = L"Could not locate the selected package body.";
			return false;
		}
		auto const body = name + 1;
		std::wstring newName = L"Package_1";
		for (std::size_t n = 2; std::any_of(m_elements.begin(), m_elements.end(), [&parentId, &newName](ModelElement const& element)
			{ return element.parentId == parentId && element.name == newName; }); ++n)
		{
			newName = L"Package_" + std::to_wstring(n);
		}
		std::vector<std::wstring> allocated;
		if (body->text == L";")
		{
			m_source.replace(body->begin, body->end - body->begin, L" {\n    package " + newName + L" { " + UniqueIdAttribute(m_source, allocated) + L" }\n}");
		}
		else if (body->text == L"{")
		{
			std::size_t depth{};
			auto close = body;
			for (; close != tokens.end(); ++close)
			{
				if (close->text == L"{") ++depth;
				else if (close->text == L"}" && --depth == 0) break;
			}
			if (close == tokens.end())
			{
				error = L"The selected package has an unclosed body.";
				return false;
			}
			m_source.insert(close->begin, L"\n    package " + newName + L" { " + UniqueIdAttribute(m_source, allocated) + L" }\n");
		}
		else
		{
			error = L"This package declaration is not supported for editing.";
			return false;
		}
		if (m_source.compare(0, IdentityDefinition().size(), IdentityDefinition()) != 0)
			m_source.insert(0, IdentityDefinition());
		Parse();
		return true;
	}

	bool SysMLModel::AddActionParameter(std::wstring const& actionId)
	{
		std::wstring ownerError;
		auto const mutableOwner = FindMutableOwner(actionId, ownerError);
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->AddActionParameter(actionId);
			if (result) Parse();
			return result;
		}
		auto const action = std::find_if(m_elements.begin(), m_elements.end(), [&actionId](ModelElement const& element)
		{
			return element.id == actionId && (element.kind == ModelElementKind::ActionDefinition || element.kind == ModelElementKind::ActionUsage);
		});
		if (action == m_elements.end()) return false;
		std::wstring parameterName = L"input_1";
		for (std::size_t index = 2; std::any_of(m_elements.begin(), m_elements.end(), [&action, &parameterName](ModelElement const& element)
		{
			return element.parentId == action->id && element.kind == ModelElementKind::ActionParameter && element.name == parameterName;
		}); ++index)
		{
			parameterName = L"input_" + std::to_wstring(index);
		}
		auto const tokens = Tokenize(m_source);
		auto token = std::find_if(tokens.begin(), tokens.end(), [&action](Token const& candidate) { return candidate.begin == action->sourceNameStart; });
		if (token == tokens.end()) return false;
		++token;
		while (token != tokens.end() && token->text != L"{" && token->text != L";" && token->text != L"}") ++token;
		if (token == tokens.end() || token->text == L"}") return false;
		auto const parameter = std::wstring(L"\n        in item ") + parameterName + L";";
		if (token->text == L";") m_source.replace(token->begin, token->end - token->begin, L" {" + parameter + L"\n    }");
		else m_source.insert(token->end, parameter);
		Parse();
		return true;
	}

	bool SysMLModel::InsertOwnedElement(std::wstring const& ownerId, ModelElementKind kind, std::wstring const& declaration, std::wstring const& name, std::wstring& error)
	{
		auto const owner = std::find_if(m_elements.begin(), m_elements.end(), [&ownerId](ModelElement const& element)
		{
			return element.id == ownerId && (element.kind == ModelElementKind::Package || element.kind == ModelElementKind::PartDefinition || element.kind == ModelElementKind::ActionDefinition);
		});
		if (owner == m_elements.end())
		{
			error = L"Select a package, part definition or action definition.";
			return false;
		}
		if (IsBuiltinLibrary(m_source, *owner))
		{
			error = L"The built-in viewpoint library cannot be edited.";
			return false;
		}
		auto identityCheck = m_source;
		if (!EnsureIdentityDefinition(identityCheck))
		{
			error = L"UveElementIdentity conflicts with the identity metadata definition.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		auto body = std::find_if(tokens.begin(), tokens.end(), [&owner](Token const& token) { return token.begin == owner->sourceNameStart; });
		if (body == tokens.end())
		{
			error = L"Could not locate the selected definition.";
			return false;
		}
		++body;
		while (body != tokens.end() && body->text != L"{" && body->text != L";" && body->text != L"}") ++body;
		if (body == tokens.end() || body->text == L"}")
		{
			error = L"The selected definition has an unsupported or incomplete body.";
			return false;
		}
		auto close = body;
		if (body->text == L"{")
		{
			std::size_t depth{};
			for (; close != tokens.end(); ++close)
			{
				if (close->text == L"{") ++depth;
				else if (close->text == L"}" && --depth == 0) break;
			}
			if (close == tokens.end())
			{
				error = L"The selected definition has an unclosed body.";
				return false;
			}
		}
		auto const previous = m_source;
		std::vector<std::wstring> allocated;
		auto const child = L"\n    " + declaration + L" { " + UniqueIdAttribute(m_source, allocated) + L" }\n";
		if (body->text == L";") m_source.replace(body->begin, body->end - body->begin, L" {" + child + L"}");
		else m_source.insert(close->begin, child);
		if (m_source.compare(0, IdentityDefinition().size(), IdentityDefinition()) != 0)
			m_source.insert(0, IdentityDefinition());
		Parse();
		if (std::none_of(m_elements.begin(), m_elements.end(), [&ownerId, kind, &name](ModelElement const& element)
			{ return element.parentId == ownerId && element.kind == kind && element.name == name; }))
		{
			m_source = previous;
			Parse();
			error = L"The new element could not be parsed; the model was not changed.";
			return false;
		}
		return true;
	}

	bool SysMLModel::InstantiateDefinition(std::wstring const& definitionId, std::wstring& createdId, std::wstring& error)
	{
		createdId.clear();
		auto const mutableOwner = FindMutableOwner(definitionId, error);
		if (!error.empty()) return false;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->InstantiateDefinition(definitionId, createdId, error);
			if (result) Parse();
			return result;
		}
		auto const definition = std::find_if(m_elements.begin(), m_elements.end(), [&definitionId](ModelElement const& element) { return element.id == definitionId; });
		if (definition == m_elements.end() || (definition->kind != ModelElementKind::PartDefinition && definition->kind != ModelElementKind::ActionDefinition))
		{
			error = L"Only part and action definitions can be instantiated in a view.";
			return false;
		}
		auto const kind = definition->kind == ModelElementKind::PartDefinition ? ModelElementKind::PartUsage : ModelElementKind::ActionUsage;
		auto const keyword = kind == ModelElementKind::PartUsage ? L"part " : L"action ";
		auto const ownerId = definition->parentId;
		auto const definitionName = definition->name;
		auto const tokens = Tokenize(m_source);
		std::wstring name = definitionName + L"_1";
		for (std::size_t n = 2; std::any_of(tokens.begin(), tokens.end(), [&name](Token const& token) { return token.text == name; }); ++n)
			name = definitionName + L"_" + std::to_wstring(n);
		if (!InsertOwnedElement(ownerId, kind, keyword + name + L" : " + definitionName, name, error)) return false;
		auto const created = std::find_if(m_elements.begin(), m_elements.end(), [&ownerId, kind, &name](ModelElement const& element)
			{ return element.parentId == ownerId && element.kind == kind && element.name == name; });
		createdId = created->id;
		return true;
	}

	bool SysMLModel::CreatePort(std::wstring const& ownerId, std::wstring& error)
	{
		auto const mutableOwner = FindMutableOwner(ownerId, error);
		if (!error.empty()) return false;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->CreatePort(ownerId, error);
			if (result) Parse();
			return result;
		}
		auto const target = std::find_if(m_elements.begin(), m_elements.end(), [&ownerId](ModelElement const& element) { return element.id == ownerId; });
		if (target == m_elements.end())
		{
			error = L"Select a part or action definition or a typed usage.";
			return false;
		}
		auto actualOwnerId = ownerId;
		if (target->kind == ModelElementKind::PartUsage || target->kind == ModelElementKind::ActionUsage)
		{
			actualOwnerId = DefinitionForUsage(m_source, m_elements, *target);
			if (actualOwnerId.empty())
			{
				error = L"The usage definition could not be resolved in the open file.";
				return false;
			}
		}
		auto const resolvedOwner = std::find_if(m_elements.begin(), m_elements.end(), [&actualOwnerId](ModelElement const& element) { return element.id == actualOwnerId; });
		if (resolvedOwner == m_elements.end() || (resolvedOwner->kind != ModelElementKind::PartDefinition && resolvedOwner->kind != ModelElementKind::ActionDefinition))
		{
			error = L"Ports must be owned by a part or action definition.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		std::wstring name = L"port_1";
		for (std::size_t n = 2; std::any_of(tokens.begin(), tokens.end(), [&name](Token const& token) { return token.text == name; }); ++n)
			name = L"port_" + std::to_wstring(n);
		return InsertOwnedElement(actualOwnerId, ModelElementKind::PortUsage, L"port " + name, name, error);
	}

	bool SysMLModel::InstantiatePortDefinition(std::wstring const& definitionId, std::wstring const& ownerId, std::wstring& createdId, std::wstring& error)
	{
		createdId.clear();
		auto const definitionOwner = FindMutableOwner(definitionId, error);
		if (!error.empty()) return false;
		auto const usageOwner = FindMutableOwner(ownerId, error);
		if (!error.empty()) return false;
		if (definitionOwner && usageOwner && definitionOwner != usageOwner)
		{
			error = L"Port definitions cannot be instantiated across separate source files.";
			return false;
		}
		auto const mutableOwner = definitionOwner ? definitionOwner : usageOwner;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->InstantiatePortDefinition(definitionId, ownerId, createdId, error);
			if (result) Parse();
			return result;
		}
		auto const definition = std::find_if(m_elements.begin(), m_elements.end(), [&definitionId](ModelElement const& element) { return element.id == definitionId && element.kind == ModelElementKind::PortDefinition; });
		auto const owner = std::find_if(m_elements.begin(), m_elements.end(), [&ownerId](ModelElement const& element) { return element.id == ownerId; });
		if (definition == m_elements.end() || owner == m_elements.end())
		{
			error = L"Drop the port definition onto a part or action.";
			return false;
		}
		auto actualOwnerId = ownerId;
		if (owner->kind == ModelElementKind::PartUsage || owner->kind == ModelElementKind::ActionUsage)
			actualOwnerId = DefinitionForUsage(m_source, m_elements, *owner);
		auto const actualOwner = std::find_if(m_elements.begin(), m_elements.end(), [&actualOwnerId](ModelElement const& element) { return element.id == actualOwnerId; });
		if (actualOwner == m_elements.end() || (actualOwner->kind != ModelElementKind::PartDefinition && actualOwner->kind != ModelElementKind::ActionDefinition))
		{
			error = L"The destination must be a part or action with a resolvable local definition.";
			return false;
		}
		auto context = actualOwner;
		while (context != m_elements.end() && context->id != definition->parentId)
		{
			if (std::any_of(m_elements.begin(), m_elements.end(), [&context, &definition](ModelElement const& element)
				{ return element.parentId == context->id && element.name == definition->name; }))
			{
				error = L"The port definition name is shadowed in the destination.";
				return false;
			}
			auto const parentId = context->parentId;
			context = std::find_if(m_elements.begin(), m_elements.end(), [&parentId](ModelElement const& element) { return element.id == parentId; });
		}
		if (context == m_elements.end())
		{
			error = L"The port definition must be visible in the destination's enclosing namespace.";
			return false;
		}
		auto const definitionName = definition->name;
		auto const tokens = Tokenize(m_source);
		std::wstring name = definitionName + L"_1";
		for (std::size_t n = 2; std::any_of(tokens.begin(), tokens.end(), [&name](Token const& token) { return token.text == name; }); ++n)
			name = definitionName + L"_" + std::to_wstring(n);
		if (!InsertOwnedElement(actualOwnerId, ModelElementKind::PortUsage, L"port " + name + L" : " + definitionName, name, error)) return false;
		auto const created = std::find_if(m_elements.begin(), m_elements.end(), [&actualOwnerId, &name](ModelElement const& element)
			{ return element.parentId == actualOwnerId && element.kind == ModelElementKind::PortUsage && element.name == name; });
		createdId = created->id;
		return true;
	}

	bool SysMLModel::AddInterface(std::wstring const& fromId, std::wstring const& toId, std::wstring& error)
	{
		auto const fromOwner = FindMutableOwner(fromId, error);
		if (!error.empty()) return false;
		auto const toOwner = FindMutableOwner(toId, error);
		if (!error.empty()) return false;
		if (fromOwner && toOwner && fromOwner != toOwner)
		{
			error = L"Interfaces cannot connect ports owned by separate source files.";
			return false;
		}
		auto const mutableOwner = fromOwner ? fromOwner : toOwner;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->AddInterface(fromId, toId, error);
			if (result) Parse();
			return result;
		}
		auto find = [this](std::wstring const& id) -> ModelElement const*
		{
			auto const it = std::find_if(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; });
			return it == m_elements.end() ? nullptr : &*it;
		};
		auto const from = find(fromId);
		auto const to = find(toId);
		if (!from || !to || from == to || from->kind != ModelElementKind::PortUsage || to->kind != ModelElementKind::PortUsage)
		{
			error = L"Connect two different port usages.";
			return false;
		}
		auto paths = [&find](ModelElement const* port)
		{
			std::vector<std::pair<std::wstring, std::wstring>> result;
			auto path = port->name;
			auto current = find(port->parentId);
			while (current)
			{
				if (current->kind == ModelElementKind::PartDefinition || current->kind == ModelElementKind::ActionDefinition)
				{
					result.emplace_back(current->id, path);
					break;
				}
				if (current->kind != ModelElementKind::PartUsage && current->kind != ModelElementKind::ActionUsage) break;
				path = current->name + L"." + path;
				current = find(current->parentId);
			}
			return result;
		};
		auto const fromPaths = paths(from);
		auto const toPaths = paths(to);
		if (fromPaths.empty() || toPaths.empty() || fromPaths.front().first != toPaths.front().first)
		{
			error = L"Ports must belong to the same part or action definition, directly or through owned usages.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		std::wstring name = L"interface_1";
		for (std::size_t n = 2; std::any_of(tokens.begin(), tokens.end(), [&name](Token const& token) { return token.text == name; }); ++n)
			name = L"interface_" + std::to_wstring(n);
		auto const previous = m_source;
		if (!InsertOwnedElement(fromPaths.front().first, ModelElementKind::InterfaceUsage,
			L"interface " + name + L" connect " + fromPaths.front().second + L" to " + toPaths.front().second, name, error)) return false;
		auto const created = std::find_if(m_elements.begin(), m_elements.end(), [&fromPaths, &name](ModelElement const& element)
			{ return element.parentId == fromPaths.front().first && element.kind == ModelElementKind::InterfaceUsage && element.name == name; });
		if (created == m_elements.end() || std::none_of(m_interfaces.begin(), m_interfaces.end(), [&created, &fromId, &toId](ModelInterface const& connection)
			{ return connection.id == created->id && connection.fromId == fromId && connection.toId == toId; }))
		{
			m_source = previous;
			Parse();
			error = L"The interface endpoints could not be resolved; the model was not changed.";
			return false;
		}
		return true;
	}

	bool SysMLModel::MoveElement(std::wstring const& elementId, std::wstring const& ownerId, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error)
	{
		idChanges.clear();
		auto const elementOwner = FindMutableOwner(elementId, error);
		if (!error.empty()) return false;
		auto const targetOwner = FindMutableOwner(ownerId, error);
		if (!error.empty()) return false;
		if (elementOwner && targetOwner && elementOwner != targetOwner)
		{
			error = L"Elements cannot be moved across separate source files.";
			return false;
		}
		auto const mutableOwner = elementOwner ? elementOwner : targetOwner;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->MoveElement(elementId, ownerId, idChanges, error);
			if (result) Parse();
			return result;
		}
		auto const element = std::find_if(m_elements.begin(), m_elements.end(), [&elementId](ModelElement const& item) { return item.id == elementId; });
		auto const owner = std::find_if(m_elements.begin(), m_elements.end(), [&ownerId](ModelElement const& item) { return item.id == ownerId; });
		if (element == m_elements.end() || owner == m_elements.end() || element->id == owner->id ||
			(owner->kind != ModelElementKind::Package && owner->kind != ModelElementKind::PartDefinition && owner->kind != ModelElementKind::ActionDefinition))
		{
			error = L"Drop onto a different package, part definition, or action definition.";
			return false;
		}
		if (element->parentId == ownerId)
		{
			error = L"The element already belongs to that owner.";
			return false;
		}
		if (element->inherited)
		{
			error = L"An inherited port must be moved in its declaring definition.";
			return false;
		}
		if ((element->kind == ModelElementKind::Package && owner->kind != ModelElementKind::Package) ||
			(element->kind != ModelElementKind::Package && element->kind != ModelElementKind::PartDefinition &&
			 element->kind != ModelElementKind::PartUsage && element->kind != ModelElementKind::ActionDefinition &&
			 element->kind != ModelElementKind::ActionUsage && element->kind != ModelElementKind::PortDefinition &&
			 element->kind != ModelElementKind::PortUsage))
		{
			error = L"Moving this element kind is not supported.";
			return false;
		}
		for (auto current = owner; current != m_elements.end(); )
		{
			if (current->id == elementId)
			{
				error = L"An element cannot be moved into itself or its descendants.";
				return false;
			}
			auto const parentId = current->parentId;
			current = std::find_if(m_elements.begin(), m_elements.end(), [&parentId](ModelElement const& item) { return item.id == parentId; });
		}
		if (std::any_of(m_elements.begin(), m_elements.end(), [&ownerId, &element](ModelElement const& item) { return item.parentId == ownerId && item.name == element->name; }))
		{
			error = L"The destination already contains an element with that name.";
			return false;
		}
		if (IsBuiltinLibrary(m_source, *element) || IsBuiltinLibrary(m_source, *owner))
		{
			error = L"The built-in viewpoint library cannot be moved or edited.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		auto name = std::find_if(tokens.begin(), tokens.end(), [&element](Token const& token) { return token.begin == element->sourceNameStart; });
		auto targetName = std::find_if(tokens.begin(), tokens.end(), [&owner](Token const& token) { return token.begin == owner->sourceNameStart; });
		if (name == tokens.end() || targetName == tokens.end()) { error = L"Could not locate the declarations."; return false; }
		auto start = name;
		while (start != tokens.begin() && (start - 1)->text != L";" && (start - 1)->text != L"{" && (start - 1)->text != L"}") --start;
		auto end = name + 1;
		while (end != tokens.end() && end->text != L"{" && end->text != L";" && end->text != L"}") ++end;
		if (end == tokens.end() || end->text == L"}") { error = L"The declaration is incomplete."; return false; }
		if (end->text == L"{")
		{
			std::size_t depth{};
			for (; end != tokens.end(); ++end)
			{
				if (end->text == L"{") ++depth;
				else if (end->text == L"}" && --depth == 0) break;
			}
			if (end == tokens.end()) { error = L"The declaration has an unclosed body."; return false; }
		}
		auto targetBody = targetName + 1;
		while (targetBody != tokens.end() && targetBody->text != L"{" && targetBody->text != L";" && targetBody->text != L"}") ++targetBody;
		if (targetBody == tokens.end() || targetBody->text == L"}") { error = L"The destination has an incomplete body."; return false; }
		auto targetClose = targetBody;
		if (targetBody->text == L"{")
		{
			std::size_t depth{};
			for (; targetClose != tokens.end(); ++targetClose)
			{
				if (targetClose->text == L"{") ++depth;
				else if (targetClose->text == L"}" && --depth == 0) break;
			}
			if (targetClose == tokens.end()) { error = L"The destination has an unclosed body."; return false; }
		}
		auto const beginOffset = start->begin;
		auto const endOffset = end->end;
		auto const precedingEnd = start == tokens.begin() ? 0 : (start - 1)->end;
		auto const leading = m_source.substr(precedingEnd, beginOffset - precedingEnd);
		if (leading.find(L"//") != std::wstring::npos || leading.find(L"/*") != std::wstring::npos)
		{
			error = L"Moving an element with preceding comments is not supported.";
			return false;
		}
		auto const previousElements = m_elements;
		auto const oldQualified = element->qualifiedName;
		auto const newQualified = owner->qualifiedName + L"." + element->name;
		if (std::any_of(tokens.begin(), tokens.end(), [beginOffset, endOffset](Token const& token)
			{ return token.begin >= beginOffset && token.begin < endOffset &&
				(token.text == L":" || token.text == L"import" || token.text == L"connect" || token.text == L"from" || token.text == L"then"); }))
		{
			error = L"Moving declarations with references is not supported because their meaning could change.";
			return false;
		}
		for (auto const& item : previousElements)
		{
			if (item.qualifiedName != oldQualified && item.qualifiedName.find(oldQualified + L".") != 0) continue;
			if (std::any_of(tokens.begin(), tokens.end(), [&item, beginOffset, endOffset](Token const& token)
				{ return token.text == item.name && (token.begin < beginOffset || token.begin >= endOffset); }))
			{
				error = L"An element being moved is referenced elsewhere; update references manually before moving.";
				return false;
			}
		}
		auto const previous = m_source;
		auto const declaration = m_source.substr(beginOffset, endOffset - beginOffset);
		auto insertAt = targetClose->begin;
		bool const targetSemicolon = targetBody->text == L";";
		m_source.erase(beginOffset, endOffset - beginOffset);
		if (insertAt > beginOffset) insertAt -= endOffset - beginOffset;
		if (targetSemicolon) m_source.replace(insertAt, 1, L" {\n    " + declaration + L"\n}");
		else m_source.insert(insertAt, L"\n    " + declaration + L"\n");
		Parse();
		for (auto const& item : previousElements)
		{
			if (item.qualifiedName != oldQualified && item.qualifiedName.find(oldQualified + L".") != 0) continue;
			auto const updatedName = newQualified + item.qualifiedName.substr(oldQualified.size());
			auto const updated = std::find_if(m_elements.begin(), m_elements.end(), [&item, &updatedName](ModelElement const& candidate)
				{ return candidate.kind == item.kind && candidate.qualifiedName == updatedName; });
			if (updated == m_elements.end())
			{
				m_source = previous;
				Parse();
				idChanges.clear();
				error = L"The moved element could not be parsed; the model was not changed.";
				return false;
			}
			idChanges.emplace_back(item.id, updated->id);
		}
		return true;
	}

	bool SysMLModel::AddPart()
	{
		auto identityCheck = m_source;
		if (!EnsureIdentityDefinition(identityCheck)) return false;
		auto const typeName = UniqueName(L"Component", ModelElementKind::PartDefinition);
		auto const usageName = UniqueName(L"part", ModelElementKind::PartUsage);
		std::vector<std::wstring> allocated;
		auto const definitionId = UniqueIdAttribute(m_source, allocated);
		auto const usageId = UniqueIdAttribute(m_source, allocated);
		InsertIntoPackage(L"part def " + typeName + L" { " + definitionId + L" }\n    part " + usageName + L" : " + typeName + L" { " + usageId + L" }\n");
		if (m_source.compare(0, IdentityDefinition().size(), IdentityDefinition()) != 0)
			m_source.insert(0, IdentityDefinition());
		Parse();
		return true;
	}

	bool SysMLModel::AddActionFlow()
	{
		auto identityCheck = m_source;
		if (!EnsureIdentityDefinition(identityCheck)) return false;
		auto const behaviorName = UniqueName(L"Behavior", ModelElementKind::ActionDefinition);
		auto const firstName = L"Start";
		auto const secondName = L"Finish";
		auto const actionNamesUsed = [this](std::wstring const& name)
		{
			return std::any_of(m_elements.begin(), m_elements.end(), [&name](ModelElement const& element)
			{
				return element.name == name;
			});
		};
		auto uniqueStepName = [&actionNamesUsed](std::wstring const& base)
		{
			auto result = base;
			for (std::size_t index = 2; actionNamesUsed(result); ++index)
			{
				result = base + std::to_wstring(index);
			}
			return result;
		};
		auto const firstStep = uniqueStepName(firstName);
		auto const secondStep = uniqueStepName(secondName);
		std::vector<std::wstring> allocated;
		auto const behaviorId = UniqueIdAttribute(m_source, allocated);
		auto const firstId = UniqueIdAttribute(m_source, allocated);
		auto const secondId = UniqueIdAttribute(m_source, allocated);
		InsertIntoPackage(L"action def " + behaviorName + L" {\n        " + behaviorId +
			L"\n        action " + firstStep + L" { " + firstId + L" }\n        action " + secondStep +
			L" { " + secondId + L" }\n        first " + firstStep + L" then " + secondStep + L";\n    }\n");
		if (m_source.compare(0, IdentityDefinition().size(), IdentityDefinition()) != 0)
			m_source.insert(0, IdentityDefinition());
		Parse();
		return true;
	}

	bool SysMLModel::AddToPackage(std::wstring const& ownerId, bool actionFlow, std::wstring& error)
	{
		auto const mutableOwner = FindMutableOwner(ownerId, error);
		if (!error.empty()) return false;
		if (mutableOwner && mutableOwner != this)
		{
			auto const result = mutableOwner->AddToPackage(ownerId, actionFlow, error);
			if (result) Parse();
			return result;
		}
		auto const owner = std::find_if(m_elements.begin(), m_elements.end(), [&ownerId](ModelElement const& element)
			{ return element.id == ownerId && element.kind == ModelElementKind::Package; });
		if (owner == m_elements.end() || IsBuiltinLibrary(m_source, *owner))
		{
			error = L"Drop onto an editable package.";
			return false;
		}
		auto const tokens = Tokenize(m_source);
		auto name = std::find_if(tokens.begin(), tokens.end(), [&owner](Token const& token) { return token.begin == owner->sourceNameStart; });
		if (name == tokens.end() || name + 1 == tokens.end()) { error = L"Could not locate the package body."; return false; }
		auto const body = name + 1;
		auto const previous = m_source;
		if (body->text == L";")
		{
			m_source.replace(body->begin, body->end - body->begin, L" {}");
			m_packageInsertOffset = body->begin + 2;
		}
		else if (body->text == L"{")
		{
			std::size_t depth{};
			auto close = body;
			for (; close != tokens.end(); ++close)
			{
				if (close->text == L"{") ++depth;
				else if (close->text == L"}" && --depth == 0) break;
			}
			if (close == tokens.end()) { error = L"The package has an unclosed body."; return false; }
			m_packageInsertOffset = close->begin;
		}
		else { error = L"This package declaration is not supported for editing."; return false; }
		if (!(actionFlow ? AddActionFlow() : AddPart()))
		{
			m_source = previous;
			Parse();
			error = L"UveElementIdentity conflicts with the identity metadata definition.";
			return false;
		}
		return true;
	}

	void SysMLModel::FindElementOwners(std::wstring const& id, std::vector<SysMLModel*>& owners)
	{
		if (std::any_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element)
			{ return element.sourcePath.empty() && element.id == id; }))
			owners.push_back(this);
		for (auto& file : m_importedFiles)
		{
			if (file.model) file.model->FindElementOwners(id, owners);
		}
	}

	SysMLModel* SysMLModel::FindMutableOwner(std::wstring const& id, std::wstring& error)
	{
		error.clear();
		std::vector<SysMLModel*> owners;
		FindElementOwners(id, owners);
		if (owners.size() > 1)
		{
			error = L"The selected element identity is ambiguous across project files.";
			return nullptr;
		}
		return owners.empty() ? nullptr : owners.front();
	}

	bool SysMLModel::SetProperty(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error)
	{
		idChanges.clear();
		auto const owner = FindMutableOwner(elementId, error);
		if (!error.empty()) return false;
		if (owner && owner != this)
		{
			auto const result = owner->SetProperty(elementId, propertyKey, value, idChanges, error);
			if (result) Parse();
			return result;
		}
		auto const element = std::find_if(m_elements.begin(), m_elements.end(), [&elementId](ModelElement const& candidate) { return candidate.id == elementId; });
		if (element == m_elements.end())
		{
			error = L"The selected model element no longer exists.";
			return false;
		}
		auto const property = std::find_if(element->properties.begin(), element->properties.end(), [&propertyKey](ModelProperty const& candidate) { return candidate.key == propertyKey; });
		if (property == element->properties.end() || !property->editable)
		{
			error = L"This property is not editable.";
			return false;
		}
		if (property->value == value) return true;

		auto start = property->sourceStart;
		auto end = property->sourceEnd;
		std::wstring replacement = value;
		if (propertyKey == L"name")
		{
			if (!IsSimpleName(value))
			{
				error = L"Names must be simple SysML identifiers (letters, digits, or underscores).";
				return false;
			}
			if (element->kind == ModelElementKind::PortUsage || element->kind == ModelElementKind::PartUsage || element->kind == ModelElementKind::ActionUsage)
			{
				auto usedByInterface = [this, &element](std::wstring const& id)
				{
					auto current = std::find_if(m_elements.begin(), m_elements.end(), [&id](ModelElement const& candidate) { return candidate.id == id; });
					while (current != m_elements.end())
					{
						if (current->id == element->id || (current->inherited && current->sourceNameStart == element->sourceNameStart)) return true;
						auto const parentId = current->parentId;
						current = std::find_if(m_elements.begin(), m_elements.end(), [&parentId](ModelElement const& candidate) { return candidate.id == parentId; });
					}
					return false;
				};
				if (std::any_of(m_interfaces.begin(), m_interfaces.end(), [&usedByInterface](ModelInterface const& connection)
					{ return usedByInterface(connection.fromId) || usedByInterface(connection.toId); }))
				{
					error = L"This element is used by an interface; update its references manually before renaming.";
					return false;
				}
			}
			if (element->kind == ModelElementKind::Package || element->kind == ModelElementKind::ViewUsage)
			{
				if (std::any_of(m_elements.begin(), m_elements.end(), [&element, &value](ModelElement const& other)
					{ return other.parentId == element->parentId && other.name == value && other.id != element->id; }))
				{
					error = L"An element with that name already exists in this package.";
					return false;
				}
				auto const tokens = Tokenize(m_source);
				if (std::any_of(tokens.begin(), tokens.end(), [&element](Token const& token)
					{ return token.text == element->name && token.begin != element->sourceNameStart; }))
				{
					error = L"The name occurs elsewhere in the source; rename references manually first.";
					return false;
				}
			}
		}
		else if (propertyKey == L"type")
		{
			if (!IsQualifiedName(value))
			{
				error = L"Type references must be qualified identifiers, such as Component or Library::Component.";
				return false;
			}
			if (property->value.empty()) replacement = L" : " + value;
		}
		else if (propertyKey == L"abstract")
		{
			if (value != L"true" && value != L"false")
			{
				error = L"Abstract must be true or false.";
				return false;
			}
			if (value == L"true")
			{
				start = end;
				replacement = L"abstract ";
			}
			else
			{
				replacement.clear();
			}
		}
		else
		{
			error = L"This property has no source editor.";
			return false;
		}

		auto const previousElements = m_elements;
		m_source.replace(start, end - start, replacement);
		auto const delta = static_cast<std::ptrdiff_t>(replacement.size()) - static_cast<std::ptrdiff_t>(end - start);
		Parse();
		for (auto const& previous : previousElements)
		{
			auto newNameStart = previous.sourceNameStart;
			if (previous.sourceNameStart >= end)
			{
				newNameStart = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(newNameStart) + delta);
			}
			else if (previous.sourceNameStart >= start)
			{
				newNameStart = start;
			}
			auto parentId = previous.parentId;
			if (previous.inherited)
			{
				auto const parentChange = std::find_if(idChanges.begin(), idChanges.end(), [&parentId](auto const& change) { return change.first == parentId; });
				if (parentChange != idChanges.end()) parentId = parentChange->second;
			}
			auto const updated = std::find_if(m_elements.begin(), m_elements.end(), [&previous, newNameStart, &parentId](ModelElement const& candidate)
			{
				return candidate.kind == previous.kind && candidate.sourceNameStart == newNameStart &&
					candidate.inherited == previous.inherited && (!previous.inherited || candidate.parentId == parentId);
			});
			if (updated != m_elements.end() && previous.id != updated->id)
			{
				idChanges.emplace_back(previous.id, updated->id);
			}
		}
		return true;
	}

	std::wstring const& SysMLModel::Source() const noexcept { return m_source; }
	std::filesystem::path const& SysMLModel::Path() const noexcept { return m_path; }
	std::vector<ModelElement> const& SysMLModel::Elements() const noexcept { return m_elements; }
	std::vector<ModelImport> const& SysMLModel::Imports() const noexcept { return m_imports; }
	std::vector<ModelView> const& SysMLModel::Views() const noexcept { return m_views; }
	std::vector<ModelFlow> const& SysMLModel::Flows() const noexcept { return m_flows; }
	std::vector<ModelInterface> const& SysMLModel::Interfaces() const noexcept { return m_interfaces; }
	std::vector<std::wstring> const& SysMLModel::Diagnostics() const noexcept { return m_diagnostics; }

	std::wstring SysMLModel::UniqueName(std::wstring const& prefix, ModelElementKind kind) const
	{
		auto candidate = prefix + L"_1";
		for (std::size_t index = 2; std::any_of(m_elements.begin(), m_elements.end(), [&candidate, kind](ModelElement const& element)
		{
			return element.kind == kind && element.name == candidate;
		}); ++index)
		{
			candidate = prefix + L"_" + std::to_wstring(index);
		}
		return candidate;
	}

	void SysMLModel::InsertIntoPackage(std::wstring const& text)
	{
		if (m_packageInsertOffset == std::wstring::npos)
		{
			if (!m_source.empty() && m_source.back() != L'\n') m_source += L"\n";
			std::vector<std::wstring> allocated;
			m_source += L"\npackage UveSysML2 {\n    " + UniqueIdAttribute(m_source + text, allocated) + L"\n    " + text + L"}\n";
			return;
		}
		auto insertion = text;
		if (m_packageInsertOffset > 0 && m_source[m_packageInsertOffset - 1] == L'\n') insertion.insert(0, L"    ");
		else insertion.insert(0, L"\n    ");
		m_source.insert(m_packageInsertOffset, insertion);
	}

	void SysMLModel::Parse()
	{
		m_elements.clear();
		m_imports.clear();
		m_views.clear();
		m_flows.clear();
		m_interfaces.clear();
		m_diagnostics.clear();
		m_packageInsertOffset = std::wstring::npos;
		m_rootPackageId.clear();
		auto const tokens = Tokenize(m_source);
		auto const unmatched = (std::numeric_limits<std::size_t>::max)();
		std::vector<std::size_t> matching(tokens.size(), unmatched);
		std::vector<std::size_t> openBraces;
		for (std::size_t i = 0; i < tokens.size(); ++i)
		{
			if (tokens[i].text == L"{") openBraces.push_back(i);
			else if (tokens[i].text == L"}")
			{
				if (openBraces.empty())
				{
					m_diagnostics.push_back(L"Found a closing brace without a matching opening brace.");
					continue;
				}
				auto const open = openBraces.back();
				openBraces.pop_back();
				matching[open] = i;
				matching[i] = open;
			}
		}
		if (!openBraces.empty()) m_diagnostics.push_back(L"The model contains an unclosed block.");

		std::vector<Scope> packages;
		std::vector<Scope> actions;
		std::vector<Scope> elementScopes;
		for (std::size_t i = 0; i + 1 < tokens.size(); ++i)
		{
			if (tokens[i].text == L"package" && m_source[tokens[i].begin] != L'\'')
			{
				auto const nameIndex = i + 1;
				if (!IsSimpleName(tokens[nameIndex].text) || nameIndex + 1 >= tokens.size() ||
					(tokens[nameIndex + 1].text != L"{" && tokens[nameIndex + 1].text != L";"))
				{
					m_diagnostics.push_back(L"Unsupported or malformed package declaration.");
					continue;
				}
				auto const j = nameIndex + 1;
				if (tokens[j].text == L";" || matching[j] != unmatched)
				{
					auto const name = tokens[nameIndex].text;
					std::wstring parentId;
					std::wstring qualifiedName = name;
					auto parentPackage = packages.end();
					for (auto scope = packages.begin(); scope != packages.end(); ++scope)
					{
						if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
							(parentPackage == packages.end() || scope->open > parentPackage->open))
						{
							parentPackage = scope;
						}
					}
					if (parentPackage != packages.end())
					{
						parentId = parentPackage->id;
						qualifiedName = parentPackage->qualifiedName + L"." + name;
					}
					auto const id = ElementId(ModelElementKind::Package, qualifiedName);
					if (std::any_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
					{
						m_diagnostics.push_back(L"Duplicate package name: " + qualifiedName);
						continue;
					}
					if (tokens[j].text == L"{") packages.push_back({ tokens[j].begin, tokens[matching[j]].begin, name, id, qualifiedName });
					m_elements.push_back({ id, name, qualifiedName, parentId, ModelElementKind::Package, tokens[nameIndex].begin, tokens[nameIndex].end, {} });
					m_elements.back().visibility = VisibilityBefore(tokens, i);
				}
			}
			if ((tokens[i].text == L"view" || tokens[i].text == L"viewpoint") && m_source[tokens[i].begin] != L'\'')
			{
				bool const isDefinition = tokens[i + 1].text == L"def";
				if (!isDefinition) continue;
				auto const nameIndex = i + 2;
				if (nameIndex >= tokens.size() || !IsSimpleName(tokens[nameIndex].text)) continue;
				auto package = packages.end();
				for (auto scope = packages.begin(); scope != packages.end(); ++scope)
					if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
						(package == packages.end() || scope->open > package->open)) package = scope;
				auto const parentId = package == packages.end() ? std::wstring{} : package->id;
				auto const qualifiedName = package == packages.end() ? tokens[nameIndex].text : package->qualifiedName + L"." + tokens[nameIndex].text;
				auto const kind = tokens[i].text == L"viewpoint" ? ModelElementKind::ViewpointDefinition : ModelElementKind::ViewDefinition;
				auto const id = ElementId(kind, qualifiedName);
				if (std::any_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
				{
					m_diagnostics.push_back(L"Duplicate view or viewpoint name: " + qualifiedName);
					continue;
				}
				m_elements.push_back({ id, tokens[nameIndex].text, qualifiedName, parentId, kind, tokens[nameIndex].begin, tokens[nameIndex].end, {} });
				m_elements.back().visibility = VisibilityBefore(tokens, i);
			}
		}

		for (std::size_t i = 0; i + 1 < tokens.size(); ++i)
		{
			if (tokens[i].text != L"view" || m_source[tokens[i].begin] == L'\'') continue;
			if (tokens[i + 1].text == L"def") continue;
			auto const nameIndex = i + 1;
			if (!IsSimpleName(tokens[nameIndex].text) ||
				nameIndex + 5 >= tokens.size() || tokens[nameIndex + 1].text != L":" ||
				tokens[nameIndex + 2].text != L"UveViewpoints" || tokens[nameIndex + 3].text != L":" ||
				tokens[nameIndex + 4].text != L":") continue;
			auto package = packages.end();
			for (auto scope = packages.begin(); scope != packages.end(); ++scope)
				if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
					(package == packages.end() || scope->open > package->open)) package = scope;
			auto const parentId = package == packages.end() ? std::wstring{} : package->id;
			auto const qualifiedName = package == packages.end() ? tokens[nameIndex].text : package->qualifiedName + L"." + tokens[nameIndex].text;
			auto const id = ElementId(ModelElementKind::ViewUsage, qualifiedName);
			if (std::any_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
			{
				m_diagnostics.push_back(L"Duplicate view or viewpoint name: " + qualifiedName);
				continue;
			}
			auto const& definitions = ViewDefinitions();
			auto const definition = std::find_if(definitions.begin(), definitions.end(), [&tokens, nameIndex](ViewDefinition const& candidate)
				{ return candidate.name == tokens[nameIndex + 5].text; });
			auto const library = std::find_if(m_elements.begin(), m_elements.end(), [this](ModelElement const& element)
				{ return IsBuiltinLibrary(m_source, element); });
			if (definition == definitions.end() || library == m_elements.end())
			{
				m_diagnostics.push_back(L"Unsupported view definition for " + tokens[nameIndex].text + L".");
				continue;
			}
			m_views.push_back({ id, tokens[nameIndex].text, definition->kind });
			m_elements.push_back({ id, tokens[nameIndex].text, qualifiedName, parentId, ModelElementKind::ViewUsage, tokens[nameIndex].begin, tokens[nameIndex].end, {} });
			m_elements.back().visibility = VisibilityBefore(tokens, i);
		}

		for (std::size_t i = 0; i + 1 < tokens.size(); ++i)
		{
			if (tokens[i].text != L"requirement" || m_source[tokens[i].begin] == L'\'') continue;
			if (i > 0 && (tokens[i - 1].text == L"." || tokens[i - 1].text == L":")) continue;

			bool const isDefinition = tokens[i + 1].text == L"def";
			auto nameIndex = i + (isDefinition ? 2 : 1);
			std::wstring identifier;
			if (nameIndex + 2 < tokens.size() && tokens[nameIndex].text == L"<" &&
				m_source[tokens[nameIndex + 1].begin] == L'\'' && tokens[nameIndex + 2].text == L">")
			{
				identifier = tokens[nameIndex + 1].text;
				nameIndex += 3;
			}
			if (nameIndex >= tokens.size() || !IsSimpleName(tokens[nameIndex].text))
			{
				m_diagnostics.push_back(L"Unsupported or malformed requirement declaration.");
				continue;
			}

			std::wstring typeName;
			auto declarationEnd = nameIndex + 1;
			if (!isDefinition)
			{
				if (declarationEnd + 1 >= tokens.size() || tokens[declarationEnd].text != L":" ||
					!IsSimpleName(tokens[declarationEnd + 1].text))
				{
					m_diagnostics.push_back(L"Requirement usages must declare a simple requirement definition type.");
					continue;
				}
				typeName = tokens[declarationEnd + 1].text;
				declarationEnd += 2;
			}
			if (declarationEnd >= tokens.size() ||
				(tokens[declarationEnd].text != L"{" && tokens[declarationEnd].text != L";"))
			{
				m_diagnostics.push_back(L"Unsupported or malformed requirement declaration.");
				continue;
			}

			auto package = packages.end();
			for (auto scope = packages.begin(); scope != packages.end(); ++scope)
			{
				if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
					(package == packages.end() || scope->open > package->open)) package = scope;
			}
			auto const parentId = package == packages.end() ? std::wstring{} : package->id;
			auto const qualifiedName = package == packages.end() ? tokens[nameIndex].text :
				package->qualifiedName + L"." + tokens[nameIndex].text;
			auto const kind = isDefinition ? ModelElementKind::RequirementDefinition : ModelElementKind::RequirementUsage;
			auto const id = ElementId(kind, qualifiedName);
			if (std::any_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
			{
				m_diagnostics.push_back(L"Duplicate requirement name: " + qualifiedName);
				continue;
			}

			auto const bodyStart = tokens[declarationEnd].text == L"{" ? declarationEnd : unmatched;
			auto const bodyEnd = bodyStart != unmatched && matching[bodyStart] != unmatched ? matching[bodyStart] : unmatched;
			if (bodyStart != unmatched && bodyEnd == unmatched)
			{
				m_diagnostics.push_back(L"Requirement declaration contains an unclosed block: " + qualifiedName);
				continue;
			}
			m_elements.push_back({ id, tokens[nameIndex].text, qualifiedName, parentId, kind,
				tokens[nameIndex].begin, tokens[nameIndex].end, {} });
			auto& element = m_elements.back();
			element.visibility = VisibilityBefore(tokens, i);
			if (!identifier.empty())
				element.properties.push_back({ L"identifier", L"Identifier", identifier, ModelPropertyType::ReadOnly, false, 0, 0 });
			if (!typeName.empty())
				element.properties.push_back({ L"type", L"Requirement Definition", typeName, ModelPropertyType::ReadOnly, false, 0, 0 });
			if (bodyStart != unmatched)
			{
				for (auto index = bodyStart + 1; index < bodyEnd; ++index)
				{
					if (tokens[index].text != L"subject" || index + 3 >= bodyEnd ||
						!IsSimpleName(tokens[index + 1].text) || tokens[index + 2].text != L":") continue;
					auto const typeStart = index + 3;
					auto typeEnd = typeStart;
					std::wstring subjectType;
					while (typeEnd < bodyEnd && tokens[typeEnd].text != L";")
						subjectType += tokens[typeEnd++].text;
					if (typeEnd < bodyEnd && IsQualifiedName(subjectType))
					{
						element.properties.push_back({ L"subject", L"Requirement Subject",
							tokens[index + 1].text + L" : " + subjectType, ModelPropertyType::ReadOnly, false, 0, 0 });
						break;
					}
				}
				auto const text = DocumentationText(m_source, tokens, bodyStart, bodyEnd);
				if (!text.empty())
					element.properties.push_back({ L"doc", L"Requirement Text", text, ModelPropertyType::ReadOnly, false, 0, 0 });
			}
		}

		for (std::size_t i = 0; i < tokens.size(); ++i)
		{
			if (m_source[tokens[i].begin] == L'\'' || (tokens[i].text != L"part" && tokens[i].text != L"action" &&
				tokens[i].text != L"port" && tokens[i].text != L"interface")) continue;
			if (i > 0 && (tokens[i - 1].text == L"." || tokens[i - 1].text == L":")) continue;
			auto const isPart = tokens[i].text == L"part";
			auto const isAction = tokens[i].text == L"action";
			auto const isPort = tokens[i].text == L"port";
			auto const isDefinition = i + 1 < tokens.size() && tokens[i + 1].text == L"def";
			auto const nameIndex = i + (isDefinition ? 2 : 1);
			if (nameIndex >= tokens.size() || !IsSimpleName(tokens[nameIndex].text)) continue;

			auto const position = tokens[i].begin;
			auto elementParent = elementScopes.end();
			for (auto scope = elementScopes.begin(); scope != elementScopes.end(); ++scope)
			{
				if (scope->open < position && position < scope->close && (elementParent == elementScopes.end() || scope->open > elementParent->open)) elementParent = scope;
			}
			auto package = packages.end();
			for (auto scope = packages.begin(); scope != packages.end(); ++scope)
			{
				if (scope->open < position && position < scope->close && (package == packages.end() || scope->open > package->open)) package = scope;
			}
			std::wstring parentId;
			std::wstring qualifiedName;
			if (elementParent != elementScopes.end() && (package == packages.end() || elementParent->open > package->open))
			{
				parentId = elementParent->id;
				qualifiedName = elementParent->qualifiedName + L"." + tokens[nameIndex].text;
			}
			else if (package != packages.end())
			{
				parentId = package->id;
				qualifiedName = package->qualifiedName + L"." + tokens[nameIndex].text;
			}
			else
			{
				qualifiedName = tokens[nameIndex].text;
			}
			auto const kind = isPart
				? (isDefinition ? ModelElementKind::PartDefinition : ModelElementKind::PartUsage)
				: isAction ? (isDefinition ? ModelElementKind::ActionDefinition : ModelElementKind::ActionUsage)
				: isPort ? (isDefinition ? ModelElementKind::PortDefinition : ModelElementKind::PortUsage)
				: (isDefinition ? ModelElementKind::InterfaceDefinition : ModelElementKind::InterfaceUsage);
			auto const id = ElementId(kind, qualifiedName);
			if (std::none_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
			{
				m_elements.push_back({ id, tokens[nameIndex].text, qualifiedName, parentId, kind, tokens[nameIndex].begin, tokens[nameIndex].end, {} });
				m_elements.back().visibility = VisibilityBefore(tokens, i);
				auto openIndex = nameIndex + 1;
				while (openIndex < tokens.size() && tokens[openIndex].text != L"{" && tokens[openIndex].text != L";" && tokens[openIndex].text != L"}") ++openIndex;
				if (openIndex < tokens.size() && tokens[openIndex].text == L"{" && matching[openIndex] != unmatched)
				{
					Scope scope{ tokens[openIndex].begin, tokens[matching[openIndex]].begin, tokens[nameIndex].text, id, qualifiedName };
					elementScopes.push_back(scope);
					if (isAction) actions.push_back(std::move(scope));
				}
			}
		}

		for (auto& element : m_elements)
		{
			if (element.kind != ModelElementKind::RequirementUsage) continue;
			auto const type = std::find_if(element.properties.begin(), element.properties.end(), [](ModelProperty const& property)
				{ return property.key == L"type"; });
			if (type == element.properties.end()) continue;
			auto const definition = std::find_if(m_elements.begin(), m_elements.end(), [&element, &type](ModelElement const& candidate)
				{ return candidate.kind == ModelElementKind::RequirementDefinition &&
					candidate.parentId == element.parentId && candidate.name == type->value; });
			if (definition == m_elements.end())
			{
				m_diagnostics.push_back(L"Requirement definition not found in the same package: " + type->value);
				continue;
			}
			auto const subject = std::find_if(definition->properties.begin(), definition->properties.end(), [](ModelProperty const& property)
				{ return property.key == L"subject"; });
			if (subject != definition->properties.end() &&
				std::none_of(element.properties.begin(), element.properties.end(), [](ModelProperty const& property)
					{ return property.key == L"subject"; }))
				element.properties.push_back(*subject);
		}

		std::unordered_map<std::wstring, std::wstring> uniqueIds;
		for (auto& element : m_elements)
		{
			auto const nameToken = std::find_if(tokens.begin(), tokens.end(), [&element](Token const& token) { return token.begin == element.sourceNameStart; });
			if (nameToken == tokens.end()) continue;
			auto const nameIndex = static_cast<std::size_t>(std::distance(tokens.begin(), nameToken));
			bool const editableName = element.kind == ModelElementKind::Package ||
				element.kind != ModelElementKind::ViewDefinition && element.kind != ModelElementKind::ViewpointDefinition;
			element.properties.push_back({ L"name", L"Name", element.name, editableName ? ModelPropertyType::Text : ModelPropertyType::ReadOnly, editableName, element.sourceNameStart, element.sourceNameEnd });
			element.properties.push_back({ L"metaclass", L"SysMLv2 Type", KindName(element.kind), ModelPropertyType::ReadOnly, false, 0, 0 });
			element.properties.push_back({ L"qualifiedName", L"Qualified Name", element.qualifiedName, ModelPropertyType::ReadOnly, false, 0, 0 });
			element.properties.push_back({ L"visibility", L"Visibility", element.visibility, ModelPropertyType::ReadOnly, false, 0, 0 });
			if (HasUniqueId(element.kind))
			{
				std::wstring value;
				std::size_t count{};
				bool malformed = false;
				auto body = nameIndex + 1;
				while (body < tokens.size() && tokens[body].text != L"{" && tokens[body].text != L";" && tokens[body].text != L"}") ++body;
				if (body < tokens.size() && tokens[body].text == L"{" && matching[body] != unmatched)
				{
					auto const end = matching[body];
					for (auto index = body + 1; index < end; ++index)
					{
						if (tokens[index].text == L"{" && matching[index] != unmatched)
						{
							index = matching[index];
							continue;
						}
						if (tokens[index].text != L"@" || index + 1 >= end || tokens[index + 1].text != L"UveElementIdentity") continue;
						++count;
						if (index + 2 >= end || tokens[index + 2].text != L"{" || matching[index + 2] == unmatched)
						{
							malformed = true;
							continue;
						}
						auto const close = matching[index + 2];
						auto const start = index + 3;
						if (close != start + 3 || tokens[start].text != L"uniqueID" ||
							tokens[start + 1].text != L"=" || tokens[start + 2].text != L";")
						{
							malformed = true;
						}
						else
						{
							auto const begin = tokens[start + 1].end;
							auto const finish = tokens[start + 2].begin;
							auto raw = m_source.substr(begin, finish - begin);
							auto const first = raw.find_first_not_of(L" \t\r\n");
							auto const last = raw.find_last_not_of(L" \t\r\n");
							if (first == std::wstring::npos || last - first != 37 || raw[first] != L'"' || raw[last] != L'"')
								malformed = true;
							else
								value = raw.substr(first + 1, 36);
						}
						index = close;
					}
				}
				if (count == 0)
				{
					value = L"(missing)";
					m_diagnostics.push_back(L"Missing uniqueID metadata: " + element.qualifiedName);
				}
				else if (count != 1 || malformed || !IsGuid(value))
				{
					value = L"(invalid)";
					m_diagnostics.push_back(L"Invalid or repeated uniqueID metadata: " + element.qualifiedName);
				}
				else
				{
					auto normalized = value;
					std::transform(normalized.begin(), normalized.end(), normalized.begin(), towlower);
					auto const inserted = uniqueIds.emplace(normalized, element.qualifiedName);
					if (!inserted.second)
						m_diagnostics.push_back(L"Duplicate uniqueID: " + inserted.first->second + L" and " + element.qualifiedName);
				}
				element.properties.push_back({ L"uniqueID", L"uniqueID", value, ModelPropertyType::ReadOnly, false, 0, 0 });
			}
			if (!element.parentId.empty())
			{
				auto const parent = std::find_if(m_elements.begin(), m_elements.end(), [&element](ModelElement const& candidate) { return candidate.id == element.parentId; });
				if (parent != m_elements.end())
				{
					element.properties.push_back({ L"owner", L"Owning Element", parent->qualifiedName, ModelPropertyType::ReadOnly, false, 0, 0 });
				}
			}

			if (element.kind == ModelElementKind::PartDefinition || element.kind == ModelElementKind::ActionDefinition)
			{
				auto const keywordIndex = nameIndex - 2;
				auto const isAbstract = keywordIndex > 0 && tokens[keywordIndex - 1].text == L"abstract";
				auto const propertyStart = isAbstract ? tokens[keywordIndex - 1].begin : tokens[keywordIndex].begin;
				element.properties.push_back({ L"abstract", L"Abstract", isAbstract ? L"true" : L"false", ModelPropertyType::Boolean, true, propertyStart, tokens[keywordIndex].begin });
			}
			else if (element.kind == ModelElementKind::PartUsage)
			{
				std::wstring typeName;
				auto typeStart = element.sourceNameEnd;
				auto typeEnd = typeStart;
				if (nameIndex + 2 < tokens.size() && tokens[nameIndex + 1].text == L":")
				{
					auto typeIndex = nameIndex + 2;
					typeStart = tokens[typeIndex].begin;
					typeEnd = tokens[typeIndex].end;
					typeName = tokens[typeIndex].text;
					while (typeIndex + 3 < tokens.size() && tokens[typeIndex + 1].text == L":" && tokens[typeIndex + 2].text == L":" )
					{
						typeName += L"::" + tokens[typeIndex + 3].text;
						typeIndex += 3;
						typeEnd = tokens[typeIndex].end;
					}
				}
				element.properties.push_back({ L"type", L"Type", typeName, ModelPropertyType::Reference, true, typeStart, typeEnd });
			}
		}

		std::vector<ModelElement> inheritedPorts;
		for (auto const& usage : m_elements)
		{
			auto const definitionId = DefinitionForUsage(m_source, m_elements, usage);
			if (definitionId.empty()) continue;
			for (auto const& port : m_elements)
			{
				if (port.parentId != definitionId || port.kind != ModelElementKind::PortUsage) continue;
				if (std::any_of(m_elements.begin(), m_elements.end(), [&usage, &port](ModelElement const& element)
					{ return element.parentId == usage.id && element.name == port.name; })) continue;
				auto inherited = port;
				inherited.parentId = usage.id;
				inherited.qualifiedName = usage.qualifiedName + L"." + port.name;
				inherited.id = ElementId(ModelElementKind::PortUsage, inherited.qualifiedName);
				inherited.inherited = true;
				for (auto& property : inherited.properties)
				{
					property.editable = false;
					if (property.key == L"name") property.type = ModelPropertyType::ReadOnly;
					else if (property.key == L"qualifiedName") property.value = inherited.qualifiedName;
					else if (property.key == L"owner") property.value = usage.qualifiedName;
				}
				inherited.properties.push_back({ L"origin", L"Declared In", port.qualifiedName, ModelPropertyType::ReadOnly, false, 0, 0 });
				inheritedPorts.push_back(std::move(inherited));
			}
		}
		m_elements.insert(m_elements.end(), inheritedPorts.begin(), inheritedPorts.end());

		for (auto const& element : m_elements)
		{
			if (element.kind != ModelElementKind::InterfaceUsage) continue;
			auto const nameToken = std::find_if(tokens.begin(), tokens.end(), [&element](Token const& token) { return token.begin == element.sourceNameStart; });
			if (nameToken == tokens.end()) continue;
			auto cursor = static_cast<std::size_t>(std::distance(tokens.begin(), nameToken)) + 1;
			if (cursor >= tokens.size() || tokens[cursor].text != L"connect") continue;
			++cursor;
			auto resolvePath = [&tokens, &cursor, this, &element]() -> std::wstring
			{
				auto ownerId = element.parentId;
				for (;;)
				{
					if (cursor >= tokens.size() || !IsSimpleName(tokens[cursor].text)) return {};
					ModelElement const* found = nullptr;
					for (auto const& candidate : m_elements)
					{
						if (candidate.parentId != ownerId || candidate.name != tokens[cursor].text) continue;
						if (found) return {};
						found = &candidate;
					}
					if (!found) return {};
					++cursor;
					if (cursor >= tokens.size() || tokens[cursor].text != L".")
						return found->kind == ModelElementKind::PortUsage ? found->id : std::wstring{};
					if (found->kind != ModelElementKind::PartUsage && found->kind != ModelElementKind::ActionUsage) return {};
					ownerId = found->id;
					++cursor;
				}
			};
			auto const fromId = resolvePath();
			if (fromId.empty() || cursor >= tokens.size() || tokens[cursor].text != L"to")
			{
				m_diagnostics.push_back(L"Unresolved interface endpoints: " + element.qualifiedName);
				continue;
			}
			++cursor;
			auto const toId = resolvePath();
			if (toId.empty() || fromId == toId || cursor >= tokens.size() || (tokens[cursor].text != L"{" && tokens[cursor].text != L";"))
			{
				m_diagnostics.push_back(L"Unresolved interface endpoints: " + element.qualifiedName);
				continue;
			}
			m_interfaces.push_back({ element.id, fromId, toId });
		}

		for (auto const& scope : actions)
		{
			for (auto i = std::find_if(tokens.begin(), tokens.end(), [&scope](Token const& token) { return token.begin == scope.open; }); i != tokens.end();)
			{
				auto const openIndex = static_cast<std::size_t>(std::distance(tokens.begin(), i));
				auto const closeIndex = matching[openIndex];
				if (closeIndex == unmatched) break;
				for (std::size_t index = openIndex + 1; index + 1 < closeIndex; ++index)
				{
					if (tokens[index].text == L"{" && matching[index] != unmatched)
					{
						index = matching[index];
						continue;
					}
					auto direction = tokens[index].text;
					if (direction != L"in" && direction != L"out" && direction != L"inout") continue;
					auto nameIndex = index + 1;
					if (tokens[nameIndex].text == L"item" || tokens[nameIndex].text == L"attribute" || tokens[nameIndex].text == L"ref") ++nameIndex;
					if (nameIndex >= closeIndex || !IsSimpleName(tokens[nameIndex].text)) continue;
					auto const qualifiedName = scope.qualifiedName + L"." + tokens[nameIndex].text;
				ModelElement parameter{ ElementId(ModelElementKind::ActionParameter, qualifiedName), tokens[nameIndex].text, qualifiedName, scope.id, ModelElementKind::ActionParameter, tokens[nameIndex].begin, tokens[nameIndex].end, {} };
					parameter.properties.push_back({ L"name", L"Name", parameter.name, ModelPropertyType::Text, true, parameter.sourceNameStart, parameter.sourceNameEnd });
					parameter.properties.push_back({ L"metaclass", L"SysMLv2 Type", L"action-parameter", ModelPropertyType::ReadOnly, false, 0, 0 });
					parameter.properties.push_back({ L"qualifiedName", L"Qualified Name", qualifiedName, ModelPropertyType::ReadOnly, false, 0, 0 });
					parameter.properties.push_back({ L"direction", L"Direction", direction, ModelPropertyType::ReadOnly, false, 0, 0 });
					auto typeIndex = nameIndex + 1;
					if (typeIndex + 1 < closeIndex && tokens[typeIndex].text == L":" && tokens[typeIndex + 1].text == L":") typeIndex += 2;
					if (typeIndex + 1 < closeIndex && tokens[typeIndex].text == L":") ++typeIndex;
					if (typeIndex < closeIndex && tokens[typeIndex].text != L";" && tokens[typeIndex].text != L"{")
						parameter.properties.push_back({ L"type", L"Type", tokens[typeIndex].text, ModelPropertyType::ReadOnly, false, 0, 0 });
					m_elements.push_back(std::move(parameter));
				}
				break;
			}
		}

		std::unordered_map<std::wstring, std::wstring> childIds;
		for (auto const& element : m_elements)
		{
			if (element.kind == ModelElementKind::ActionUsage)
			{
				auto const separator = element.qualifiedName.find_last_of(L'.');
				auto const localName = separator == std::wstring::npos ? element.qualifiedName : element.qualifiedName.substr(separator + 1);
				childIds.emplace(element.parentId + L"|" + localName, element.id);
			}
		}
		for (auto const& scope : actions)
		{
			auto const firstToken = std::find_if(tokens.begin(), tokens.end(), [&scope](Token const& token) { return token.begin == scope.open; });
			if (firstToken == tokens.end()) continue;
			auto const openIndex = static_cast<std::size_t>(std::distance(tokens.begin(), firstToken));
			auto const closeIndex = matching[openIndex];
			if (closeIndex == unmatched) continue;
			for (std::size_t i = openIndex + 1; i + 3 < closeIndex; ++i)
			{
				if (std::any_of(actions.begin(), actions.end(), [&scope, &tokens, i](Scope const& other)
					{ return other.open > scope.open && other.close < scope.close && other.open < tokens[i].begin && tokens[i].begin < other.close; })) continue;
				if (tokens[i].text == L"first" && tokens[i + 2].text == L"then")
				{
					auto from = tokens[i + 1].text;
					auto j = i + 3;
					while (j < closeIndex)
					{
						auto const found = childIds.find(scope.id + L"|" + from);
						if (tokens[j].text.empty() || tokens[j].text == L";" || tokens[j].text == L"{") break;
						auto const target = childIds.find(scope.id + L"|" + tokens[j].text);
						if (found == childIds.end() || target == childIds.end())
						{
							m_diagnostics.push_back(L"Unresolved relationship: " + from + L" then " + tokens[j].text);
							break;
						}
						m_flows.push_back({ scope.id + L"|" + from + L"|" + tokens[j].text, from + L"To" + tokens[j].text, found->second, target->second, L"succession", L"" });
						from = tokens[j].text;
						if (j + 1 < closeIndex && tokens[j + 1].text == L"then") j += 2;
						else break;
					}
					continue;
				}

				auto const isSuccessionFlow = tokens[i].text == L"succession" && i + 1 < closeIndex && tokens[i + 1].text == L"flow";
				if (tokens[i].text == L"flow" && i > openIndex && tokens[i - 1].text == L"succession") continue;
				if (tokens[i].text != L"flow" && tokens[i].text != L"message" && !isSuccessionFlow) continue;
				auto const flowKind = tokens[i].text == L"message" ? L"message" : isSuccessionFlow ? L"succession-flow" : L"flow";
				auto cursor = i + (isSuccessionFlow ? 2 : 1);
				std::wstring flowName;
				std::wstring payload;
				if (cursor < closeIndex && tokens[cursor].text == L"of")
				{
					++cursor;
					if (cursor < closeIndex) payload = tokens[cursor++].text;
				}
				else if (cursor < closeIndex && tokens[cursor].text != L"from" && tokens[cursor].text != L"to" && tokens[cursor].text != L";")
				{
					flowName = tokens[cursor++].text;
				}
				while (cursor < closeIndex && tokens[cursor].text != L"from" && tokens[cursor].text != L";") ++cursor;
				if (cursor >= closeIndex || tokens[cursor].text != L"from") continue;
				++cursor;
				if (cursor >= closeIndex) continue;
				auto const sourceName = tokens[cursor++].text;
				while (cursor < closeIndex && tokens[cursor].text != L"to" && tokens[cursor].text != L";") ++cursor;
				if (cursor >= closeIndex || tokens[cursor].text != L"to" || cursor + 1 >= closeIndex) continue;
				++cursor;
				auto const targetName = tokens[cursor].text;
				auto const source = childIds.find(scope.id + L"|" + sourceName);
				auto const target = childIds.find(scope.id + L"|" + targetName);
				if (source == childIds.end() || target == childIds.end())
				{
					m_diagnostics.push_back(L"Unresolved relationship: " + sourceName + L" to " + targetName);
					continue;
				}
				if (flowName.empty()) flowName = sourceName + L"To" + targetName;
				m_flows.push_back({ scope.id + L"|" + flowName, flowName, source->second, target->second, flowKind, payload });
			}
		}

		for (std::size_t i = 0; i < tokens.size(); ++i)
		{
			if (tokens[i].text != L"import" || m_source[tokens[i].begin] == L'\'') continue;
			auto owner = packages.end();
			for (auto scope = packages.begin(); scope != packages.end(); ++scope)
			{
				if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
					(owner == packages.end() || scope->open > owner->open)) owner = scope;
			}
			ModelImport entry;
			if (owner != packages.end()) entry.ownerId = owner->id;
			entry.visibility = i > 0 && (tokens[i - 1].text == L"public" || tokens[i - 1].text == L"private" || tokens[i - 1].text == L"protected")
				? tokens[i - 1].text : L"unspecified";
			auto const declarationStart = entry.visibility == L"unspecified" ? tokens[i].begin : tokens[i - 1].begin;
			auto declarationEnd = i + 1;
			while (declarationEnd < tokens.size() && tokens[declarationEnd].text != L";" && tokens[declarationEnd].text != L"}") ++declarationEnd;
			auto const end = declarationEnd == tokens.size() ? m_source.size() : tokens[declarationEnd].begin;
			entry.declaration = m_source.substr(declarationStart, end - declarationStart);
			auto cursor = i + 1;
			bool unsupported = false;
			if (cursor < tokens.size() && tokens[cursor].text == L"all")
			{
				unsupported = true;
				++cursor;
			}
			while (cursor < tokens.size() && tokens[cursor].text != L";" && tokens[cursor].text != L"}")
			{
				if (!IsSimpleName(tokens[cursor].text))
				{
					unsupported = true;
					break;
				}
				if (!entry.target.empty()) entry.target += L"::";
				entry.target += tokens[cursor++].text;
				if (cursor + 1 >= tokens.size() || tokens[cursor].text != L":" || tokens[cursor + 1].text != L":") break;
				cursor += 2;
				if (cursor < tokens.size() && tokens[cursor].text == L"*")
				{
					entry.wildcard = true;
					++cursor;
					break;
				}
			}
			if (entry.target.empty() || cursor >= tokens.size() || tokens[cursor].text != L";") unsupported = true;
			{
				int depth = 0;
				auto const start = owner == packages.end() ? std::wstring::npos : owner->open;
				for (auto const& token : tokens)
				{
					if ((start != std::wstring::npos && token.begin <= start) || token.begin >= tokens[i].begin) continue;
					if (token.text == L"{") ++depth;
					else if (token.text == L"}") --depth;
				}
				if (depth != 0) unsupported = true;
			}
			if (unsupported)
			{
				entry.diagnostic = L"Unsupported or malformed import; only direct member and namespace wildcard imports are supported.";
			}
			else
			{
				auto targetName = entry.target;
				for (std::size_t pos = 0; (pos = targetName.find(L"::", pos)) != std::wstring::npos;) targetName.replace(pos++, 2, L".");
				auto context = entry.ownerId;
				auto isInside = [this](std::wstring const& ownerId, std::wstring current)
				{
					while (!current.empty())
					{
						if (current == ownerId) return true;
						auto const found = std::find_if(m_elements.begin(), m_elements.end(), [&current](ModelElement const& element) { return element.id == current; });
						if (found == m_elements.end()) break;
						current = found->parentId;
					}
					return ownerId.empty();
				};
				ModelElement const* target = nullptr;
				bool ambiguous = false;
				for (;;)
				{
					std::wstring candidate = targetName;
					if (!context.empty())
					{
						auto const parent = std::find_if(m_elements.begin(), m_elements.end(), [&context](ModelElement const& element) { return element.id == context; });
						if (parent != m_elements.end()) candidate = parent->qualifiedName + L"." + targetName;
					}
					for (auto const& element : m_elements)
					{
						if (element.qualifiedName != candidate || (entry.wildcard && element.kind != ModelElementKind::Package)) continue;
						if (target) ambiguous = true;
						else target = &element;
					}
					if (target || context.empty()) break;
					auto const parent = std::find_if(m_elements.begin(), m_elements.end(), [&context](ModelElement const& element) { return element.id == context; });
					context = parent == m_elements.end() ? L"" : parent->parentId;
				}
				bool accessible = target != nullptr;
				for (auto current = target; current; )
				{
					if (current->visibility != L"public" && !isInside(current->parentId, entry.ownerId)) accessible = false;
					auto const parentId = current->parentId;
					auto const parent = std::find_if(m_elements.begin(), m_elements.end(), [&parentId](ModelElement const& element) { return element.id == parentId; });
					current = parent == m_elements.end() ? nullptr : &*parent;
				}
				if (ambiguous) entry.diagnostic = L"Ambiguous import target: " + entry.target;
				else if (!target) entry.diagnostic = L"Import target not found in the open file: " + entry.target;
				else if (!accessible) entry.diagnostic = L"Import target is not visible: " + entry.target;
				else
				{
					entry.resolved = true;
					if (entry.wildcard)
					{
						for (auto const& member : m_elements)
						{
							if (member.parentId == target->id && (member.visibility == L"public" || isInside(target->id, entry.ownerId)))
								entry.resolvedIds.push_back(member.id);
						}
					}
					else entry.resolvedIds.push_back(target->id);
				}
			}
			if (!entry.resolved && entry.wildcard && entry.visibility == L"private" && IsSimpleName(entry.target))
			{
				auto const imported = std::find_if(m_importedFiles.begin(), m_importedFiles.end(),
					[&entry](ImportedFile const& file) { return file.target == entry.target; });
				if (imported != m_importedFiles.end())
				{
					entry.sourcePath = imported->path;
					if (!imported->model)
					{
						entry.diagnostic = L"Could not resolve import from " + imported->path.wstring() + L": " + imported->error;
					}
					else
					{
						auto const& elements = imported->model->m_elements;
						auto const package = std::find_if(elements.begin(), elements.end(), [&entry](ModelElement const& element)
							{ return element.kind == ModelElementKind::Package && element.parentId.empty() && element.name == entry.target && element.visibility == L"public"; });
						if (package == elements.end())
						{
							entry.diagnostic = L"Import target package not found in " + imported->path.wstring() + L": " + entry.target;
						}
						else
						{
							entry.resolved = true;
							entry.diagnostic.clear();
							for (auto const& member : elements)
							{
								if (member.parentId == package->id && member.visibility == L"public")
								{
									entry.resolvedIds.push_back(member.id);
									entry.resolvedNames.push_back(member.qualifiedName);
								}
							}
						}
					}
				}
			}
			if (!entry.diagnostic.empty()) m_diagnostics.push_back(entry.diagnostic);
			m_imports.push_back(std::move(entry));
		}

		for (auto const& entry : m_imports)
		{
			if (!entry.resolved || entry.sourcePath.empty()) continue;
			auto const imported = std::find_if(m_importedFiles.begin(), m_importedFiles.end(),
				[&entry](ImportedFile const& file) { return file.target == entry.target; });
			if (imported == m_importedFiles.end() || !imported->model) continue;
			auto const resourcePackage = std::find_if(imported->model->m_elements.begin(), imported->model->m_elements.end(),
				[&entry](ModelElement const& element)
				{ return element.kind == ModelElementKind::Package && element.parentId.empty() && element.name == entry.target; });
			if (resourcePackage != imported->model->m_elements.end() &&
				std::none_of(m_elements.begin(), m_elements.end(), [&resourcePackage](ModelElement const& element)
					{ return element.id == resourcePackage->id; }))
			{
				auto projectedRoot = *resourcePackage;
				if (projectedRoot.sourcePath.empty()) projectedRoot.sourcePath = imported->path;
				projectedRoot.parentId = entry.ownerId;
				m_elements.push_back(std::move(projectedRoot));
			}
			std::vector<std::wstring> pending = entry.resolvedIds;
			while (!pending.empty())
			{
				auto const id = std::move(pending.back());
				pending.pop_back();
				auto const source = std::find_if(imported->model->m_elements.begin(), imported->model->m_elements.end(),
					[&id](ModelElement const& element) { return element.id == id; });
				if (source == imported->model->m_elements.end()) continue;
				if (std::any_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
				{
					m_diagnostics.push_back(L"Ambiguous element identity in imported file: " + id);
					continue;
				}
				auto projected = *source;
				if (projected.sourcePath.empty()) projected.sourcePath = imported->path;
				projected.parentId = source->parentId;
				for (auto const& child : imported->model->m_elements)
					if (child.parentId == source->id) pending.push_back(child.id);
				m_elements.push_back(std::move(projected));
			}
		}

		auto rootPackage = std::find_if(packages.begin(), packages.end(), [&packages](Scope const& scope)
		{
			return std::none_of(packages.begin(), packages.end(), [&scope](Scope const& other)
			{
				return other.open < scope.open && scope.open < other.close;
			});
		});
		if (rootPackage != packages.end())
		{
			m_packageInsertOffset = rootPackage->close;
			m_rootPackageId = rootPackage->id;
		}
	}
}
