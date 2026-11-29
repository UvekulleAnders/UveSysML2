#include "ViewpointRules.h"

#include <algorithm>
#include <iostream>

int main()
{
	auto const& rules = uve::BuiltinViewpoints();
	auto const& definitions = uve::ViewDefinitions();
	for (auto const& rule : rules)
	{
		auto const definition = std::find_if(definitions.begin(), definitions.end(), [&rule](uve::ViewDefinition const& item)
			{ return item.kind == rule.kind; });
		if (definition == definitions.end() || uve::ViewpointLibrary().find(L"view def " + definition->name + L" ") == std::wstring::npos)
		{
			std::cerr << "A viewpoint policy has no corresponding SysML view definition.\n";
			return 1;
		}
	}
	if (rules.size() != definitions.size())
	{
		std::cerr << "The viewpoint policies and view definitions disagree.\n";
		return 1;
	}
	return 0;
}
