#pragma once

#include "ModelKinds.h"

#include <string>
#include <vector>

namespace uve
{
	enum class DefinitionDropBehavior { InstantiateUsage, NotAvailable };

	struct ViewpointRules
	{
		ViewpointKind kind;
		std::wstring name;
		std::vector<ModelElementKind> includedKinds;
		bool includeFlows;
		bool allowPart;
		bool allowActionFlow;
		bool allowActionParameter;
		bool allowPortConnections;
		DefinitionDropBehavior partDefinitionDrop;
		DefinitionDropBehavior actionDefinitionDrop;
	};

	std::vector<ViewpointRules> const& BuiltinViewpoints();
	ViewpointRules const& RulesFor(ViewpointKind kind);
	bool IncludesElement(ViewpointRules const& rules, ModelElementKind kind);

	struct ViewDefinition
	{
		ViewpointKind kind;
		std::wstring name;
	};

	std::vector<ViewDefinition> const& ViewDefinitions();
	std::wstring const& ViewpointLibrary();
}
