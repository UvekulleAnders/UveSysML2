#pragma once

#include "SysMLModel.h"

#include <optional>

namespace uve
{
	enum class DropKind { Tree, PortLink, Package, Part, Port, Action, Parameter };

	struct DropRequest
	{
		DropKind kind;
		std::wstring sourceId;
		std::wstring destinationId;
		bool canvas{};
		std::optional<ViewpointKind> viewpoint;
	};

	struct DropResult
	{
		bool success{};
		std::wstring error;
		std::wstring createdId;
		std::vector<std::pair<std::wstring, std::wstring>> idChanges;
	};

	DropResult ApplyDrop(SysMLModel& model, DropRequest const& request);
}
