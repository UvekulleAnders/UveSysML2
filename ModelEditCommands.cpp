#include "ModelEditCommands.h"
#include "ViewpointRules.h"

#include <algorithm>

namespace uve
{
	DropResult ApplyDrop(SysMLModel& model, DropRequest const& request)
	{
		DropResult result;
		auto const rules = request.viewpoint ? &RulesFor(*request.viewpoint) : nullptr;
		if (request.canvas && !rules)
		{
			result.error = L"Create or select a view before dropping onto the diagram.";
			return result;
		}
		bool const canConnect = rules && rules->allowPortConnections;
		std::vector<std::wstring> previousIds;
		if (request.canvas)
			for (auto const& element : model.Elements()) previousIds.push_back(element.id);
		auto destination = request.destinationId;
		auto find = [&model](std::wstring const& id)
		{
			return std::find_if(model.Elements().begin(), model.Elements().end(), [&id](ModelElement const& element) { return element.id == id; });
		};
		auto const source = find(request.sourceId);
		auto const target = find(destination);
		if ((request.kind == DropKind::PortLink || request.kind == DropKind::Tree) && source != model.Elements().end() &&
			source->kind == ModelElementKind::PortUsage && target != model.Elements().end() && target->kind == ModelElementKind::PortUsage)
		{
			if (!canConnect) result.error = L"Interfaces can only be created in a Static structure or Behaviour view.";
			else result.success = model.AddInterface(request.sourceId, destination, result.error);
		}
		else if (request.kind == DropKind::Tree && request.canvas)
		{
			if (source == model.Elements().end()) result.error = L"The dragged element no longer exists.";
			else if (source->kind == ModelElementKind::PortDefinition)
			{
				if (!canConnect) result.error = L"Ports are available in Static structure or Behaviour views.";
				else result.success = model.InstantiatePortDefinition(request.sourceId, destination, result.createdId, result.error);
				if (result.success)
				{
					auto const created = find(result.createdId);
					if (created != model.Elements().end())
					{
						auto const inherited = std::find_if(model.Elements().begin(), model.Elements().end(), [&destination, &created](ModelElement const& element)
							{ return element.parentId == destination && element.name == created->name && element.inherited; });
						if (inherited != model.Elements().end()) result.createdId = inherited->id;
					}
				}
			}
			else if ((source->kind == ModelElementKind::PartDefinition && rules->partDefinitionDrop != DefinitionDropBehavior::InstantiateUsage) ||
				(source->kind == ModelElementKind::ActionDefinition && rules->actionDefinitionDrop != DefinitionDropBehavior::InstantiateUsage))
				result.error = L"This definition cannot be instantiated in the selected view.";
			else result.success = model.InstantiateDefinition(request.sourceId, result.createdId, result.error);
		}
		else if (request.kind == DropKind::Tree)
		{
			result.success = model.MoveElement(request.sourceId, destination, result.idChanges, result.error);
		}
		else if (request.kind == DropKind::Port)
		{
			if (request.canvas && !canConnect) result.error = L"Ports are available in Static structure or Behaviour views.";
			else result.success = model.CreatePort(destination, result.error);
		}
		else
		{
			if (destination.empty())
			{
				auto const root = std::find_if(model.Elements().begin(), model.Elements().end(), [](ModelElement const& element)
					{ return element.kind == ModelElementKind::Package && element.parentId.empty(); });
				if (root != model.Elements().end()) destination = root->id;
			}
			if (request.kind == DropKind::Package) result.success = model.AddPackage(destination, result.error);
			else if (request.kind == DropKind::Part || request.kind == DropKind::Action)
				result.success = model.AddToPackage(destination, request.kind == DropKind::Action, result.error);
			else if (request.kind == DropKind::Parameter)
			{
				result.success = model.AddActionParameter(destination);
				if (!result.success) result.error = L"Drop the parameter onto an action definition or usage.";
			}
			else result.error = L"Drop a port onto another port to create an interface.";
		}
		if (!result.success) return result;
		if (request.canvas && result.createdId.empty() &&
			(request.kind == DropKind::Part || request.kind == DropKind::Action || request.kind == DropKind::Port))
		{
			auto const desiredKind = request.kind == DropKind::Part ? ModelElementKind::PartDefinition :
				request.kind == DropKind::Action ? ModelElementKind::ActionDefinition : ModelElementKind::PortUsage;
			auto const created = std::find_if(model.Elements().begin(), model.Elements().end(), [&previousIds, desiredKind, &destination, &request](ModelElement const& element)
				{ return element.kind == desiredKind && std::find(previousIds.begin(), previousIds.end(), element.id) == previousIds.end() &&
					(request.kind != DropKind::Port || element.parentId == destination); });
			if (created != model.Elements().end()) result.createdId = created->id;
			else if (request.kind == DropKind::Port)
			{
				auto const port = std::find_if(model.Elements().begin(), model.Elements().end(), [&previousIds](ModelElement const& element)
					{ return element.kind == ModelElementKind::PortUsage && std::find(previousIds.begin(), previousIds.end(), element.id) == previousIds.end(); });
				if (port != model.Elements().end()) result.createdId = port->id;
			}
		}
		return result;
	}
}
