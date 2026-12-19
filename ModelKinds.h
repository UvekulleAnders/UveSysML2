#pragma once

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
		PortDefinition,
		PortUsage,
		InterfaceDefinition,
		InterfaceUsage,
		RequirementDefinition,
		RequirementUsage,
		ViewpointDefinition,
		ViewDefinition,
		ViewUsage
	};

	enum class ViewpointKind { PartRelationships, ActivityRelationships, StaticStructure, Behaviour };
}
