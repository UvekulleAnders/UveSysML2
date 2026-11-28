#include "pch.h"
#include "SysMLModel.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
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

	std::wstring const& ViewpointLibrary()
	{
		static std::wstring const source =
			L"package UveViewpoints {\n"
			L"        viewpoint def PartRelationshipsViewpoint;\n"
			L"        view def PartRelationshipsView { viewpoint vp : PartRelationshipsViewpoint; }\n"
			L"        viewpoint def ActivityRelationshipsViewpoint;\n"
			L"        view def ActivityRelationshipsView { viewpoint vp : ActivityRelationshipsViewpoint; }\n"
			L"        viewpoint def StaticStructureViewpoint;\n"
			L"        view def StaticStructureView { viewpoint vp : StaticStructureViewpoint; }\n"
			L"        viewpoint def BehaviourViewpoint;\n"
			L"        view def BehaviourView { viewpoint vp : BehaviourViewpoint; }\n"
			L"    }\n";
		return source;
	}

	bool IsBuiltinLibrary(std::wstring const& source, uve::ModelElement const& element)
	{
		return element.kind == uve::ModelElementKind::Package && element.name == L"UveViewpoints" &&
			element.sourceNameStart >= 8 && source.compare(element.sourceNameStart - 8, ViewpointLibrary().size(), ViewpointLibrary()) == 0;
	}

	bool IsSimpleName(std::wstring const& value)
	{
		if (value.empty() || (!iswalpha(value.front()) && value.front() != L'_')) return false;
		return std::all_of(value.begin() + 1, value.end(), [](wchar_t character)
		{
			return iswalnum(character) || character == L'_';
		});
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

	std::wstring DecodeUtf8(std::string const& text)
	{
		if (text.empty()) return {};
		auto const required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
		if (!required) throw std::runtime_error("The SysML file is not valid UTF-8.");
		std::wstring result(static_cast<std::size_t>(required), L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), required);
		if (result.size() >= 1 && result.front() == 0xFEFF) result.erase(result.begin());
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
}

namespace uve
{
	std::vector<ViewpointRules> const& BuiltinViewpoints()
	{
		static std::vector<ViewpointRules> const rules{
			{ ViewpointKind::PartRelationships, L"Part relationships", L"PartRelationshipsView",
				{ ModelElementKind::PartDefinition, ModelElementKind::PartUsage }, false, true, false, false },
			{ ViewpointKind::ActivityRelationships, L"Activity relationships", L"ActivityRelationshipsView",
				{ ModelElementKind::ActionDefinition, ModelElementKind::ActionUsage }, true, false, true, false },
			{ ViewpointKind::StaticStructure, L"Static structure", L"StaticStructureView",
				{ ModelElementKind::PartDefinition, ModelElementKind::PartUsage }, false, true, false, false },
			{ ViewpointKind::Behaviour, L"Behaviour", L"BehaviourView",
				{ ModelElementKind::ActionDefinition, ModelElementKind::ActionUsage, ModelElementKind::ActionParameter }, true, false, true, true }
		};
		return rules;
	}

	ViewpointRules const& RulesFor(ViewpointKind kind)
	{
		auto const& rules = BuiltinViewpoints();
		auto const found = std::find_if(rules.begin(), rules.end(), [kind](ViewpointRules const& rule) { return rule.kind == kind; });
		if (found == rules.end()) throw std::invalid_argument("Unknown viewpoint.");
		return *found;
	}

	bool IncludesElement(ViewpointRules const& rules, ModelElementKind kind)
	{
		return std::find(rules.includedKinds.begin(), rules.includedKinds.end(), kind) != rules.includedKinds.end();
	}

	void SysMLModel::NewModel()
	{
		m_path.clear();
		m_source = L"package UveSysML2 {\n}\n";
		Parse();
	}

	bool SysMLModel::LoadText(std::wstring source)
	{
		m_source = std::move(source);
		Parse();
		return true;
	}

	bool SysMLModel::AddView(ViewpointKind viewpoint, std::wstring& viewId, std::wstring& error)
	{
		viewId.clear();
		auto const& rule = RulesFor(viewpoint);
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
		auto const tokens = Tokenize(m_source);
		std::wstring name = L"View_1";
		for (std::size_t n = 2; std::any_of(tokens.begin(), tokens.end(), [&name](Token const& token) { return token.text == name; }); ++n)
			name = L"View_" + std::to_wstring(n);
		auto const previous = m_source;
		std::wstring text;
		if (!hasLibrary) text += ViewpointLibrary();
		text += L"    view " + name + L" : UveViewpoints::" + rule.viewDefinition + L";\n";
		InsertIntoPackage(text);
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

	bool SysMLModel::AddPackage(std::wstring const& parentId, std::wstring& error)
	{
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
		if (body->text == L";")
		{
			m_source.replace(body->begin, body->end - body->begin, L" {\n    package " + newName + L";\n}");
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
			m_source.insert(close->begin, L"\n    package " + newName + L";\n");
		}
		else
		{
			error = L"This package declaration is not supported for editing.";
			return false;
		}
		Parse();
		return true;
	}

	bool SysMLModel::AddActionParameter(std::wstring const& actionId)
	{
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
		std::size_t insertAt = action->sourceNameEnd;
		if (action->kind == ModelElementKind::ActionDefinition)
		{
			auto const brace = m_source.find(L'{', insertAt);
			if (brace != std::wstring::npos) insertAt = brace + 1;
		}
		m_source.insert(insertAt, std::wstring(L"\n        in item ") + parameterName + L";");
		Parse();
		return true;
	}

	bool SysMLModel::Open(std::filesystem::path const& path, std::wstring& error)
	{
		try
		{
			std::ifstream input(path, std::ios::binary);
			if (!input)
			{
				error = L"Could not open the selected file.";
				return false;
			}
			std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
			auto source = DecodeUtf8(bytes);
			m_source = std::move(source);
			m_path = path;
			Parse();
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
			auto bytes = EncodeUtf8(m_source);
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

	bool SysMLModel::AddPart()
	{
		auto const typeName = UniqueName(L"Component", ModelElementKind::PartDefinition);
		auto const usageName = UniqueName(L"part", ModelElementKind::PartUsage);
		InsertIntoPackage(L"part def " + typeName + L";\n    part " + usageName + L" : " + typeName + L";\n");
		Parse();
		return true;
	}

	bool SysMLModel::AddActionFlow()
	{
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
		InsertIntoPackage(L"action def " + behaviorName + L" {\n        action " + firstStep + L";\n        action " + secondStep + L";\n        first " + firstStep + L" then " + secondStep + L";\n    }\n");
		Parse();
		return true;
	}

	bool SysMLModel::SetProperty(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value, std::vector<std::pair<std::wstring, std::wstring>>& idChanges, std::wstring& error)
	{
		idChanges.clear();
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
			auto const updated = std::find_if(m_elements.begin(), m_elements.end(), [&previous, newNameStart](ModelElement const& candidate)
			{
				return candidate.kind == previous.kind && candidate.sourceNameStart == newNameStart;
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
			m_source += L"\npackage UveSysML2 {\n    " + text + L"}\n";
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
		std::vector<std::size_t> viewUsages;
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
			if (tokens[i].text == L"action" && tokens[i + 1].text == L"def" && i + 2 < tokens.size())
			{
				auto const name = tokens[i + 2].text;
				auto package = packages.end();
				for (auto scope = packages.begin(); scope != packages.end(); ++scope)
				{
					if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
						(package == packages.end() || scope->open > package->open))
					{
						package = scope;
					}
				}
				auto const parentId = package == packages.end() ? std::wstring{} : package->id;
				auto const qualifiedName = package == packages.end() ? name : package->qualifiedName + L"." + name;
				auto const id = ElementId(ModelElementKind::ActionDefinition, qualifiedName);
				if (i + 3 < tokens.size() && tokens[i + 3].text == L"{" && matching[i + 3] != unmatched)
				{
					actions.push_back({ tokens[i + 3].begin, tokens[matching[i + 3]].begin, name, id, qualifiedName });
				}
				m_elements.push_back({ id, name, qualifiedName, parentId, ModelElementKind::ActionDefinition, tokens[i + 2].begin, tokens[i + 2].end, {} });
				m_elements.back().visibility = VisibilityBefore(tokens, i);
			}
			if ((tokens[i].text == L"view" || tokens[i].text == L"viewpoint") && m_source[tokens[i].begin] != L'\'')
			{
				bool const isDefinition = tokens[i + 1].text == L"def";
				auto const nameIndex = i + (isDefinition ? 2 : 1);
				if (nameIndex >= tokens.size() || !IsSimpleName(tokens[nameIndex].text)) continue;
				if (!isDefinition && tokens[i].text == L"viewpoint") continue;
				if (!isDefinition && (nameIndex + 5 >= tokens.size() || tokens[nameIndex + 1].text != L":" ||
					tokens[nameIndex + 2].text != L"UveViewpoints" || tokens[nameIndex + 3].text != L":" ||
					tokens[nameIndex + 4].text != L":")) continue;
				if (!isDefinition)
				{
					viewUsages.push_back(i);
					continue;
				}
				auto package = packages.end();
				for (auto scope = packages.begin(); scope != packages.end(); ++scope)
					if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
						(package == packages.end() || scope->open > package->open)) package = scope;
				auto const parentId = package == packages.end() ? std::wstring{} : package->id;
				auto const qualifiedName = package == packages.end() ? tokens[nameIndex].text : package->qualifiedName + L"." + tokens[nameIndex].text;
				auto const kind = !isDefinition ? ModelElementKind::ViewUsage :
					(tokens[i].text == L"viewpoint" ? ModelElementKind::ViewpointDefinition : ModelElementKind::ViewDefinition);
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

		for (auto const i : viewUsages)
		{
			auto const nameIndex = i + 1;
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
			auto const& rules = BuiltinViewpoints();
			auto const rule = std::find_if(rules.begin(), rules.end(), [&tokens, nameIndex](ViewpointRules const& candidate)
				{ return candidate.viewDefinition == tokens[nameIndex + 5].text; });
			auto const library = std::find_if(m_elements.begin(), m_elements.end(), [this, &parentId](ModelElement const& element)
				{ return element.parentId == parentId && IsBuiltinLibrary(m_source, element); });
			if (rule == rules.end() || library == m_elements.end())
			{
				m_diagnostics.push_back(L"Unsupported view definition for " + tokens[nameIndex].text + L".");
				continue;
			}
			m_views.push_back({ id, tokens[nameIndex].text, rule->kind });
			m_elements.push_back({ id, tokens[nameIndex].text, qualifiedName, parentId, ModelElementKind::ViewUsage, tokens[nameIndex].begin, tokens[nameIndex].end, {} });
		}

		for (std::size_t i = 0; i + 2 < tokens.size(); ++i)
		{
			if (tokens[i].text != L"action" || tokens[i + 1].text == L"def") continue;
			auto const nameIndex = i + 1;
			std::size_t openIndex = nameIndex + 1;
			while (openIndex < tokens.size() && tokens[openIndex].text != L"{" && tokens[openIndex].text != L";") ++openIndex;
			if (openIndex >= tokens.size() || tokens[openIndex].text != L"{" || matching[openIndex] == unmatched) continue;
			auto parent = actions.end();
			for (auto scope = actions.begin(); scope != actions.end(); ++scope)
			{
				if (scope->open < tokens[i].begin && tokens[i].begin < scope->close &&
					(parent == actions.end() || scope->open > parent->open)) parent = scope;
			}
			if (parent == actions.end()) continue;
			auto const qualifiedName = parent->qualifiedName + L"." + tokens[nameIndex].text;
			actions.push_back({ tokens[openIndex].begin, tokens[matching[openIndex]].begin, tokens[nameIndex].text, ElementId(ModelElementKind::ActionUsage, qualifiedName), qualifiedName });
		}

		for (std::size_t i = 0; i < tokens.size(); ++i)
		{
			if (tokens[i].text != L"part" && tokens[i].text != L"action") continue;
			auto const isPart = tokens[i].text == L"part";
			auto const isDefinition = i + 1 < tokens.size() && tokens[i + 1].text == L"def";
			if (!isPart && isDefinition) continue;
			auto const nameIndex = i + (isDefinition ? 2 : 1);
			if (nameIndex >= tokens.size() || tokens[nameIndex].text.empty()) continue;
			if (tokens[nameIndex].text == L"{" || tokens[nameIndex].text == L";" || tokens[nameIndex].text == L":" || tokens[nameIndex].text == L"=" ) continue;

			auto const position = tokens[i].begin;
			auto actionParent = actions.end();
			for (auto scope = actions.begin(); scope != actions.end(); ++scope)
			{
				if (scope->open < position && position < scope->close && (actionParent == actions.end() || scope->open > actionParent->open)) actionParent = scope;
			}
			auto package = packages.end();
			for (auto scope = packages.begin(); scope != packages.end(); ++scope)
			{
				if (scope->open < position && position < scope->close && (package == packages.end() || scope->open > package->open)) package = scope;
			}
			std::wstring parentId;
			std::wstring qualifiedName;
			if (actionParent != actions.end())
			{
				parentId = actionParent->id;
				auto const parent = std::find_if(m_elements.begin(), m_elements.end(), [&parentId](ModelElement const& element) { return element.id == parentId; });
				qualifiedName = (parent == m_elements.end() ? actionParent->name : parent->qualifiedName) + L"." + tokens[nameIndex].text;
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
				: ModelElementKind::ActionUsage;
			auto const id = ElementId(kind, qualifiedName);
			if (std::none_of(m_elements.begin(), m_elements.end(), [&id](ModelElement const& element) { return element.id == id; }))
			{
				m_elements.push_back({ id, tokens[nameIndex].text, qualifiedName, parentId, kind, tokens[nameIndex].begin, tokens[nameIndex].end, {} });
				m_elements.back().visibility = VisibilityBefore(tokens, i);
			}
		}

		for (auto& element : m_elements)
		{
			auto const nameToken = std::find_if(tokens.begin(), tokens.end(), [&element](Token const& token) { return token.begin == element.sourceNameStart; });
			if (nameToken == tokens.end()) continue;
			auto const nameIndex = static_cast<std::size_t>(std::distance(tokens.begin(), nameToken));
			bool const editableName = element.kind != ModelElementKind::ViewDefinition && element.kind != ModelElementKind::ViewpointDefinition;
			element.properties.push_back({ L"name", L"Name", element.name, editableName ? ModelPropertyType::Text : ModelPropertyType::ReadOnly, editableName, element.sourceNameStart, element.sourceNameEnd });
			element.properties.push_back({ L"metaclass", L"SysMLv2 Type", KindName(element.kind), ModelPropertyType::ReadOnly, false, 0, 0 });
			element.properties.push_back({ L"qualifiedName", L"Qualified Name", element.qualifiedName, ModelPropertyType::ReadOnly, false, 0, 0 });
			element.properties.push_back({ L"visibility", L"Visibility", element.visibility, ModelPropertyType::ReadOnly, false, 0, 0 });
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

		for (auto const& scope : actions)
		{
			for (auto i = std::find_if(tokens.begin(), tokens.end(), [&scope](Token const& token) { return token.begin == scope.open; }); i != tokens.end();)
			{
				auto const openIndex = static_cast<std::size_t>(std::distance(tokens.begin(), i));
				auto const closeIndex = matching[openIndex];
				if (closeIndex == unmatched) break;
				for (std::size_t index = openIndex + 1; index + 1 < closeIndex; ++index)
				{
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
			if (!entry.diagnostic.empty()) m_diagnostics.push_back(entry.diagnostic);
			m_imports.push_back(std::move(entry));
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
