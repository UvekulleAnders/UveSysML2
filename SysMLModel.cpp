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
		}
		return L"element";
	}

	std::wstring ElementId(uve::ModelElementKind kind, std::wstring const& qualifiedName)
	{
		return KindName(kind) + L":" + qualifiedName;
	}

	bool IsSimpleName(std::wstring const& value)
	{
		if (value.empty() || (!iswalpha(value.front()) && value.front() != L'_')) return false;
		return std::all_of(value.begin() + 1, value.end(), [](wchar_t character)
		{
			return iswalnum(character) || character == L'_';
		});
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
		m_flows.clear();
		m_diagnostics.clear();
		m_packageInsertOffset = std::wstring::npos;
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
		for (std::size_t i = 0; i + 1 < tokens.size(); ++i)
		{
			if (tokens[i].text == L"package")
			{
				for (std::size_t j = i + 1; j < tokens.size(); ++j)
				{
					if (tokens[j].text == L";") break;
					if (tokens[j].text == L"{" && matching[j] != unmatched)
					{
						auto const close = matching[j];
						auto const name = tokens[i + 1].text;
						auto const id = ElementId(ModelElementKind::Package, name);
						packages.push_back({ tokens[j].begin, tokens[close].begin, name, id });
						m_elements.push_back({ id, name, name, L"", ModelElementKind::Package, tokens[i + 1].begin, tokens[i + 1].end, {} });
						break;
					}
				}
			}
			if (tokens[i].text == L"action" && tokens[i + 1].text == L"def" && i + 2 < tokens.size())
			{
				auto const name = tokens[i + 2].text;
				auto const package = std::find_if(packages.begin(), packages.end(), [position = tokens[i].begin](Scope const& scope)
				{
					return scope.open < position && position < scope.close;
				});
				auto const parentId = package == packages.end() ? std::wstring{} : package->id;
				auto const qualifiedName = package == packages.end() ? name : package->name + L"." + name;
				auto const id = ElementId(ModelElementKind::ActionDefinition, qualifiedName);
				if (i + 3 < tokens.size() && tokens[i + 3].text == L"{" && matching[i + 3] != unmatched)
				{
					actions.push_back({ tokens[i + 3].begin, tokens[matching[i + 3]].begin, name, id });
				}
				m_elements.push_back({ id, name, qualifiedName, parentId, ModelElementKind::ActionDefinition, tokens[i + 2].begin, tokens[i + 2].end, {} });
			}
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
				qualifiedName = package->name + L"." + tokens[nameIndex].text;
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
			}
		}

		for (std::size_t i = 0; i + 2 < tokens.size(); ++i)
		{
			if (tokens[i].text != L"action" || tokens[i + 1].text == L"def") continue;
			auto const nameIndex = i + 1;
			std::size_t openIndex = nameIndex + 1;
			while (openIndex < tokens.size() && tokens[openIndex].text != L"{" && tokens[openIndex].text != L";") ++openIndex;
			if (openIndex >= tokens.size() || tokens[openIndex].text != L"{" || matching[openIndex] == unmatched) continue;
			auto const parent = std::find_if(actions.begin(), actions.end(), [position = tokens[i].begin](Scope const& scope)
			{
				return scope.open < position && position < scope.close;
			});
			if (parent == actions.end()) continue;
			auto const qualifiedName = parent->name + L"." + tokens[nameIndex].text;
			actions.push_back({ tokens[openIndex].begin, tokens[matching[openIndex]].begin, tokens[nameIndex].text, ElementId(ModelElementKind::ActionUsage, qualifiedName) });
		}

		for (auto& element : m_elements)
		{
			auto const nameToken = std::find_if(tokens.begin(), tokens.end(), [&element](Token const& token) { return token.begin == element.sourceNameStart; });
			if (nameToken == tokens.end()) continue;
			auto const nameIndex = static_cast<std::size_t>(std::distance(tokens.begin(), nameToken));
			element.properties.push_back({ L"name", L"Name", element.name, ModelPropertyType::Text, true, element.sourceNameStart, element.sourceNameEnd });
			element.properties.push_back({ L"metaclass", L"SysMLv2 Type", KindName(element.kind), ModelPropertyType::ReadOnly, false, 0, 0 });
			element.properties.push_back({ L"qualifiedName", L"Qualified Name", element.qualifiedName, ModelPropertyType::ReadOnly, false, 0, 0 });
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
					auto const qualifiedName = scope.name + L"." + tokens[nameIndex].text;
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
				if (tokens[i].text == L"first" && tokens[i + 2].text == L"then")
				{
					auto from = tokens[i + 1].text;
					auto j = i + 3;
					while (j < closeIndex)
					{
						auto const found = childIds.find(scope.id + L"|" + from);
						if (found == childIds.end() || tokens[j].text.empty() || tokens[j].text == L";" || tokens[j].text == L"{") break;
						auto const target = childIds.find(scope.id + L"|" + tokens[j].text);
						if (target == childIds.end()) break;
						m_flows.push_back({ scope.id + L"|" + from + L"|" + tokens[j].text, from + L"To" + tokens[j].text, found->second, target->second, L"succession", L"" });
						from = tokens[j].text;
						if (j + 1 < closeIndex && tokens[j + 1].text == L"then") j += 2;
						else break;
					}
					continue;
				}

				auto const isSuccessionFlow = tokens[i].text == L"succession" && i + 1 < closeIndex && tokens[i + 1].text == L"flow";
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
				if (source == childIds.end() || target == childIds.end()) continue;
				if (flowName.empty()) flowName = sourceName + L"To" + targetName;
				m_flows.push_back({ scope.id + L"|" + flowName, flowName, source->second, target->second, flowKind, payload });
			}
		}

		auto rootPackage = std::find_if(packages.begin(), packages.end(), [&packages](Scope const& scope)
		{
			return std::none_of(packages.begin(), packages.end(), [&scope](Scope const& other)
			{
				return other.open < scope.open && scope.open < other.close;
			});
		});
		if (rootPackage != packages.end()) m_packageInsertOffset = rootPackage->close;
	}
}
