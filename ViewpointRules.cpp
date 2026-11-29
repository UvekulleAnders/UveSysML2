#include "ViewpointRules.h"

#include <algorithm>
#include <stdexcept>

namespace uve
{
	std::vector<ViewpointRules> const& BuiltinViewpoints()
	{
		static std::vector<ViewpointRules> const rules{
			{ ViewpointKind::PartRelationships, L"Part relationships",
				{ ModelElementKind::PartDefinition, ModelElementKind::PartUsage }, false, true, false, false, false, DefinitionDropBehavior::InstantiateUsage, DefinitionDropBehavior::NotAvailable },
			{ ViewpointKind::ActivityRelationships, L"Activity relationships",
				{ ModelElementKind::ActionDefinition, ModelElementKind::ActionUsage }, true, false, true, false, false, DefinitionDropBehavior::NotAvailable, DefinitionDropBehavior::InstantiateUsage },
			{ ViewpointKind::StaticStructure, L"Static structure",
				{ ModelElementKind::PartDefinition, ModelElementKind::PartUsage, ModelElementKind::PortDefinition, ModelElementKind::PortUsage, ModelElementKind::InterfaceDefinition, ModelElementKind::InterfaceUsage }, false, true, false, false, true, DefinitionDropBehavior::InstantiateUsage, DefinitionDropBehavior::NotAvailable },
			{ ViewpointKind::Behaviour, L"Behaviour",
				{ ModelElementKind::ActionDefinition, ModelElementKind::ActionUsage, ModelElementKind::ActionParameter, ModelElementKind::PortDefinition, ModelElementKind::PortUsage, ModelElementKind::InterfaceDefinition, ModelElementKind::InterfaceUsage }, true, false, true, true, true, DefinitionDropBehavior::NotAvailable, DefinitionDropBehavior::InstantiateUsage }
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

	std::vector<ViewDefinition> const& ViewDefinitions()
	{
		static std::vector<ViewDefinition> const definitions{
			{ ViewpointKind::PartRelationships, L"PartRelationshipsView" },
			{ ViewpointKind::ActivityRelationships, L"ActivityRelationshipsView" },
			{ ViewpointKind::StaticStructure, L"StaticStructureView" },
			{ ViewpointKind::Behaviour, L"BehaviourView" }
		};
		return definitions;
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
}
