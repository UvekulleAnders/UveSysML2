#include "SysMLModel.h"
#include "ViewLayout.h"
#include "ViewpointRules.h"
#include "ModelEditCommands.h"
#include "RecentProjects.h"
#include "ProjectWorkspace.h"
#include <winrt/base.h>
#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	using Test = std::pair<std::string, std::function<void()>>;

	void Require(bool condition, std::string const& message)
	{
		if (!condition) throw std::runtime_error(message);
	}

	uve::ModelElement const& FindElement(uve::SysMLModel const& model, uve::ModelElementKind kind, std::wstring const& name);

	void CompanionViewPackagePathRoundTrips()
	{
		uve::SysMLModel mainModel;
		mainModel.LoadText(L"package Project { package Analysis { } }");
		auto const mainPackage = FindElement(mainModel, uve::ModelElementKind::Package, L"Analysis");
		uve::SysMLModel viewsModel;
		viewsModel.NewModel();
		std::wstring packageId, viewId, error;
		Require(viewsModel.EnsurePackagePath(mainPackage.qualifiedName, packageId, error), "Companion package path should mirror the main model.");
		Require(viewsModel.AddView(packageId, L"StructuralOverview", uve::ViewpointKind::StaticStructure, viewId, error), "View should be added to the mirrored companion package.");

		auto const directory = std::filesystem::temp_directory_path() / (L"UveCompanionViewTests-" + std::to_wstring(GetCurrentProcessId()));
		std::filesystem::create_directories(directory);
		auto const path = directory / L"ViewsAndViewpoints.sysml";
		Require(viewsModel.Save(path, error), "Companion file should save.");
		uve::SysMLModel reloaded;
		Require(reloaded.Open(path, error), "Companion file should reopen.");
		auto const view = std::find_if(reloaded.Views().begin(), reloaded.Views().end(), [](uve::ModelView const& candidate)
			{ return candidate.name == L"StructuralOverview"; });
		auto const viewElement = view == reloaded.Views().end() ? reloaded.Elements().end() : std::find_if(reloaded.Elements().begin(), reloaded.Elements().end(), [&view](uve::ModelElement const& element)
			{ return element.id == view->id && element.kind == uve::ModelElementKind::ViewUsage; });
		auto const mirroredPackage = std::find_if(reloaded.Elements().begin(), reloaded.Elements().end(), [&viewElement, &reloaded](uve::ModelElement const& element)
			{ return viewElement != reloaded.Elements().end() && element.id == viewElement->parentId; });
		Require(viewElement != reloaded.Elements().end() && mirroredPackage != reloaded.Elements().end() && mirroredPackage->qualifiedName == L"Project.Analysis",
			"Reloaded companion view should retain its mirrored package ownership.");
		std::filesystem::remove_all(directory);
	}

	void NamedViewIsAddedToSelectedPackage()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Project { package Analysis { } }");
		auto const packageId = FindElement(model, uve::ModelElementKind::Package, L"Analysis").id;
		std::wstring viewId, error;
		Require(model.AddView(packageId, L"StructuralOverview", uve::ViewpointKind::StaticStructure, viewId, error), "Named view should be created under the selected package: " + std::string(error.begin(), error.end()));
		auto const view = std::find_if(model.Elements().begin(), model.Elements().end(), [&viewId](uve::ModelElement const& element)
			{ return element.id == viewId && element.kind == uve::ModelElementKind::ViewUsage; });
		Require(view != model.Elements().end() && view->parentId == packageId, "View usage should be owned by the selected package.");
		Require(view->name == L"StructuralOverview" && model.Views().size() == 1 && model.Views().front().viewpoint == uve::ViewpointKind::StaticStructure,
			"View name and selected viewpoint should be retained.");
		Require(model.Source().find(L"package Analysis { \n        view StructuralOverview : UveViewpoints::StaticStructureView;") != std::wstring::npos,
			"Named view declaration should be inserted into the selected package.");
	}

	void NamedViewRejectsInvalidPackageAndName()
	{
		uve::SysMLModel model;
		model.NewModel();
		std::wstring viewId, error;
		Require(!model.AddView(L"missing", L"Overview", uve::ViewpointKind::Behaviour, viewId, error) && !error.empty(),
			"Unknown package should be rejected.");
		error.clear();
		auto const rootId = model.Elements().front().id;
		Require(!model.AddView(rootId, L"not a valid name", uve::ViewpointKind::Behaviour, viewId, error) && !error.empty(),
			"Invalid SysML view name should be rejected.");
		error.clear();
		Require(model.AddView(rootId, L"Overview", uve::ViewpointKind::Behaviour, viewId, error), "First named view should succeed.");
		error.clear();
		Require(!model.AddView(rootId, L"Overview", uve::ViewpointKind::StaticStructure, viewId, error) && !error.empty(),
			"Duplicate view name in a package should be rejected.");
	}

	uve::ModelElement const& FindElement(uve::SysMLModel const& model, uve::ModelElementKind kind, std::wstring const& name)
	{
		for (auto const& element : model.Elements())
		{
			if (element.kind == kind && element.name == name) return element;
		}
		throw std::runtime_error("Expected model element was not found.");
	}

	void NewModelHasRootPackage()
	{
		uve::SysMLModel model;
		model.NewModel();
		Require(model.Source().find(L"package UveSysML2") != std::wstring::npos, "New model should create the root package.");
		Require(model.Elements().size() == 1, "New model should expose its root package.");
		Require(model.Elements().front().kind == uve::ModelElementKind::Package, "Root element should be a package.");
		Require(model.Diagnostics().empty(), "New model should have no parser diagnostics.");
	}

	void ParserRecognizesPartsActionsAndOwnedParameters()
	{
		uve::SysMLModel model;
		Require(model.LoadText(L"package Demo { part def Engine; action def Run { in item fuel : Fuel; out item result : Result; action step; } }"), "LoadText should accept source text.");
		FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine");
		auto const& action = FindElement(model, uve::ModelElementKind::ActionDefinition, L"Run");
		auto const& input = FindElement(model, uve::ModelElementKind::ActionParameter, L"fuel");
		Require(input.parentId == action.id, "Parsed parameter should be owned by its action.");
		auto const direction = std::find_if(input.properties.begin(), input.properties.end(), [](uve::ModelProperty const& property) { return property.key == L"direction"; });
		Require(direction != input.properties.end() && direction->value == L"in", "Input parameter direction should be exposed.");
		FindElement(model, uve::ModelElementKind::ActionParameter, L"result");
		FindElement(model, uve::ModelElementKind::ActionUsage, L"step");
	}

	void ParserRecognizesNestedPackages()
	{
		uve::SysMLModel model;
		Require(model.LoadText(L"package Outer { package Inner { part def Engine; } }"), "LoadText should accept nested packages.");
		auto const& outer = FindElement(model, uve::ModelElementKind::Package, L"Outer");
		auto const& inner = FindElement(model, uve::ModelElementKind::Package, L"Inner");
		auto const& engine = FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine");
		Require(inner.parentId == outer.id, "Nested package should be owned by the outer package.");
		Require(engine.parentId == inner.id, "Element should be owned by the innermost package.");
		Require(inner.qualifiedName == L"Outer.Inner", "Nested package should have a qualified name.");
		Require(engine.qualifiedName == L"Outer.Inner.Engine", "Nested element should have a qualified name.");
	}

	void PackageCreationAndRename()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { package Empty; package Other; }");
		auto const emptyId = FindElement(model, uve::ModelElementKind::Package, L"Empty").id;
		auto const& emptyPackage = FindElement(model, uve::ModelElementKind::Package, L"Empty");
		auto packageName = std::find_if(emptyPackage.properties.begin(), emptyPackage.properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"name"; });
		Require(packageName != emptyPackage.properties.end() && packageName->editable,
			"Selected package name should be editable in the properties view.");
		std::wstring error;
		Require(model.AddPackage(emptyId, error), "A nested package can be added to a semicolon package.");
		auto const& child = FindElement(model, uve::ModelElementKind::Package, L"Package_1");
		Require(child.parentId == emptyId, "New package should belong to selected package.");
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		Require(!model.SetProperty(emptyId, L"name", L"Other", changes, error), "A package cannot be renamed to a sibling's name.");
		Require(model.SetProperty(emptyId, L"name", L"Changed", changes, error), "Unreferenced package can be renamed.");
		Require(FindElement(model, uve::ModelElementKind::Package, L"Package_1").qualifiedName == L"Root.Changed.Package_1", "Renaming a package updates descendant identity.");
		Require(changes.size() == 2, "Rename should remap package and descendant IDs.");
		Require(!model.AddPackage(L"missing", error), "Unknown parent must be rejected.");
	}

	void ProjectManagementRequirementsAreExposedFromSysMLFixture()
	{
		uve::SysMLModel model;
		std::wstring error;
		auto const path = std::filesystem::path{ UVESYSML2_REPO_ROOT } / L".sysml" / L"requirements.sysml";
		Require(model.Open(path, error), "The repository requirements model should open: " + std::string(error.begin(), error.end()));
		auto const requirementDefinition = std::find_if(model.Elements().begin(), model.Elements().end(), [](uve::ModelElement const& candidate)
			{ return candidate.kind == uve::ModelElementKind::RequirementDefinition && candidate.name == L"ProjectManagementRequirement"; });
		Require(requirementDefinition != model.Elements().end(), "The reusable Project management requirement definition should be exposed.");
		Require(std::none_of(requirementDefinition->properties.begin(), requirementDefinition->properties.end(), [](uve::ModelProperty const& property)
			{ return property.key == L"subject"; }),
			"The reusable definition should remain generic so each project requirement declares its own test subject.");
		auto const projectManagement = std::find_if(model.Elements().begin(), model.Elements().end(), [](uve::ModelElement const& candidate)
			{ return candidate.kind == uve::ModelElementKind::Package && candidate.name == L"ProjectManagement"; });
		Require(projectManagement != model.Elements().end() && projectManagement->parentId != L"",
			"Project management requirements should be grouped in a package.");

		struct ExpectedRequirement
		{
			std::wstring elementName;
			std::wstring identifier;
			std::wstring text;
		};
		std::vector<ExpectedRequirement> const expected{
			{ L"startupProjectSelection", L"UR-SP-PM-01", L"At startup, provide the project-selection view with New, Open existing, recent projects, and a way to select favourites." },
			{ L"newDirectorySafety", L"UR-SP-PM-02", L"New creates a project in a directory that does not exist and can be created, or in an existing empty directory. Reject a nonempty or uncreatable destination clearly; do not overwrite user files, add a recent entry, or show success on failure." },
			{ L"openExistingProjectOrFile", L"UR-SP-PM-03", L"Open existing opens either a project (.uveproject.json) or a .sysml file from an existing, possibly populated directory." },
			{ L"projectStructureFile", L"UR-SP-PM-04", L"Use Option A: the base structure is in ProjectName.sysml, with the existing views companion. Preserve the existing multi-file import, edit, and save capability; this requirement does not remove other resource files." },
			{ L"recentProjectLimitAndPresentation", L"UR-SP-PM-05", L"Show at most five recent projects, each with its name and location." },
			{ L"recentProjectSuccessRules", L"UR-SP-PM-06", L"Add a project to recents only after it has loaded or opened successfully, or a new project has saved successfully. Failed operations must not add recents or show success." },
			{ L"makeRecentProjectFavourite", L"UR-SP-PM-07", L"From a recent project, right-click and choose “Make favourite” to select it as a favourite." },
			{ L"failureNoOverwriteOrSuccess", L"UR-SP-PM-08", L"Failed New, Open, or save operations must not overwrite existing user files or report success." }
		};

		for (auto const& requirement : expected)
		{
			auto const element = std::find_if(model.Elements().begin(), model.Elements().end(), [&requirement](uve::ModelElement const& candidate)
				{ return candidate.kind == uve::ModelElementKind::RequirementUsage && candidate.name == requirement.elementName; });
			Require(element != model.Elements().end(), "A Project management requirement usage should be exposed by the model.");
			Require(element->id == L"requirement:requirements.ProjectManagement." + requirement.elementName,
				"Requirement usage identity should be stable and package-qualified.");
			auto const metaclass = std::find_if(element->properties.begin(), element->properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"metaclass"; });
			Require(metaclass != element->properties.end() && metaclass->value == L"requirement",
				"Requirement usage should be represented as a SysML requirement usage.");
			auto const identifier = std::find_if(element->properties.begin(), element->properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"identifier"; });
			Require(identifier != element->properties.end() && identifier->value == requirement.identifier,
				"Requirement's declared identifier should be exposed.");
			auto const type = std::find_if(element->properties.begin(), element->properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"type"; });
			Require(type != element->properties.end() && type->value == L"ProjectManagementRequirement",
				"Project requirement usage should retain its reusable definition type.");
			auto const subject = std::find_if(element->properties.begin(), element->properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"subject"; });
			Require(subject != element->properties.end() &&
				subject->value == L"system : structure::UveSysML2Application",
				"Project requirement usage should expose its own explicit application system subject.");
			auto const text = std::find_if(element->properties.begin(), element->properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"doc"; });
			Require(text != element->properties.end() && text->value == requirement.text,
				"Requirement documentation text should be exposed without alteration.");
		}
	}

	void ProjectEntryPointResolvesRequirementsAndSystemElement()
	{
		auto const directory = std::filesystem::path{ UVESYSML2_REPO_ROOT } / L".sysml";
		auto const projectPath = directory / L"project.sysml";
		auto const requirementsPath = directory / L"requirements.sysml";
		auto const structurePath = directory / L"structure.sysml";
		auto const viewsPath = directory / L"ViewsAndViewpoints.sysml";
		uve::SysMLModel model;
		std::wstring error;
		Require(model.Open(projectPath, error), "The repository project entry point should open: " + std::string(error.begin(), error.end()));

		Require(model.Imports().size() == 3, "The project entry point should import requirements, structure, and views resources.");
		for (auto const& [target, sourcePath] : std::vector<std::pair<std::wstring, std::filesystem::path>>{
			{ L"requirements", requirementsPath }, { L"structure", structurePath }, { L"ViewsAndViewpoints", viewsPath } })
		{
			auto const import = std::find_if(model.Imports().begin(), model.Imports().end(), [&target](uve::ModelImport const& candidate)
				{ return candidate.target == target; });
			Require(import != model.Imports().end() && import->resolved && import->sourcePath == sourcePath,
				"The project entry point should resolve each same-directory SysML companion resource.");
		}
		Require(model.Views().empty(), "The companion should not add a view when none was requested.");
		for (auto const& [kind, name] : std::vector<std::pair<uve::ModelElementKind, std::wstring>>{
			{ uve::ModelElementKind::ViewpointDefinition, L"PartRelationshipsViewpoint" },
			{ uve::ModelElementKind::ViewDefinition, L"PartRelationshipsView" },
			{ uve::ModelElementKind::ViewpointDefinition, L"ActivityRelationshipsViewpoint" },
			{ uve::ModelElementKind::ViewDefinition, L"ActivityRelationshipsView" },
			{ uve::ModelElementKind::ViewpointDefinition, L"StaticStructureViewpoint" },
			{ uve::ModelElementKind::ViewDefinition, L"StaticStructureView" },
			{ uve::ModelElementKind::ViewpointDefinition, L"BehaviourViewpoint" },
			{ uve::ModelElementKind::ViewDefinition, L"BehaviourView" } })
		{
			auto const definition = std::find_if(model.Elements().begin(), model.Elements().end(), [&kind, &name, &viewsPath](uve::ModelElement const& element)
				{ return element.kind == kind && element.name == name && element.sourcePath == viewsPath; });
			Require(definition != model.Elements().end(), "The repository companion should expose every built-in viewpoint and view definition.");
		}

		auto const systemDefinition = std::find_if(model.Elements().begin(), model.Elements().end(), [&structurePath](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::PartDefinition && element.name == L"UveSysML2Application" && element.sourcePath == structurePath; });
		Require(systemDefinition != model.Elements().end(), "The application system element should be visible from structure.sysml.");
		auto const function = std::find_if(model.Elements().begin(), model.Elements().end(), [&structurePath, &systemDefinition](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::ActionDefinition && element.name == L"SelectProject" &&
				element.parentId == systemDefinition->id && element.sourcePath == structurePath; });
		Require(function != model.Elements().end(), "UF-SP-01 should be represented as a named action owned by the application scope element.");
		auto const requirementDefinition = std::find_if(model.Elements().begin(), model.Elements().end(), [&requirementsPath](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::RequirementDefinition && element.name == L"ProjectManagementRequirement" &&
				element.sourcePath == requirementsPath; });
		Require(requirementDefinition != model.Elements().end(), "The reusable requirement definition should be linked from the project entry point.");
		Require(std::none_of(requirementDefinition->properties.begin(), requirementDefinition->properties.end(), [](uve::ModelProperty const& property)
			{ return property.key == L"subject"; }) &&
			systemDefinition->qualifiedName == L"structure.UveSysML2Application",
			"The generic requirement definition should not replace each usage's explicit subject target.");
		auto const systemUsage = std::find_if(model.Elements().begin(), model.Elements().end(), [](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::PartUsage && element.name == L"application"; });
		Require(systemUsage != model.Elements().end(), "The application system definition should have its top-level usage.");

		std::size_t requirementCount{};
		for (auto const& element : model.Elements())
		{
			if (element.kind != uve::ModelElementKind::RequirementUsage) continue;
			++requirementCount;
			Require(element.sourcePath == requirementsPath, "Imported requirement usages should retain their source file.");
			auto const subject = std::find_if(element.properties.begin(), element.properties.end(), [](uve::ModelProperty const& property)
				{ return property.key == L"subject"; });
			Require(subject != element.properties.end() &&
				subject->value == L"system : structure::UveSysML2Application",
				"Each project requirement should explicitly identify the application system element as its test subject.");
		}
		Require(requirementCount == 8, "The project entry point should expose all eight Project management requirements.");
	}

	void ImportsResolveVisibleMembersInOpenFile()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Library { part def Public; private abstract part def Hidden; package Nested; } "
			L"package Client { private import Library::*; public import Library::Public; private import Library::Hidden; private import External::*; }");
		auto const& imports = model.Imports();
		Require(imports.size() == 4, "All direct imports should be represented.");
		Require(imports[0].resolved && imports[0].wildcard && imports[0].resolvedIds.size() == 2, "Wildcard should resolve public members and exclude private members.");
		Require(imports[1].resolved && imports[1].resolvedIds.size() == 1 && imports[1].visibility == L"public", "Visible member import should resolve.");
		Require(!imports[2].resolved && !imports[2].diagnostic.empty(), "Private member should not resolve outside its owner.");
		Require(!imports[3].resolved && !imports[3].diagnostic.empty(), "External target should remain unresolved.");
	}

	struct ImportTestFiles
	{
		std::filesystem::path dir;
		std::filesystem::path project;
		std::filesystem::path resource;

		explicit ImportTestFiles(std::wstring const& prefix)
			: dir(std::filesystem::temp_directory_path() / (prefix + std::to_wstring(GetCurrentProcessId()))),
			project(dir / L"Project.sysml"), resource(dir / L"Resource.sysml")
		{
			Require(std::filesystem::create_directory(dir), "Test directory should be newly created.");
		}

		~ImportTestFiles()
		{
			std::error_code error;
			std::filesystem::remove(project, error);
			std::filesystem::remove(resource, error);
			std::filesystem::remove(dir, error);
		}
	};

	void ImportsResolveSameDirectoryResource()
	{
		ImportTestFiles const files(L"UveImportTests-");
		auto const& project = files.project;
		auto const& resource = files.resource;
		{ std::ofstream file(project); file << "package Project { private import Resource::*; }"; }
		{ std::ofstream file(resource); file << "package Resource { part def Sensor; private part def Secret; }"; }
		std::wstring error;
		uve::SysMLModel resourceModel;
		Require(resourceModel.Open(resource, error), "The resource file should open.");
		auto const sensorId = FindElement(resourceModel, uve::ModelElementKind::PartDefinition, L"Sensor").id;
		uve::SysMLModel model;
		Require(model.Open(project, error), "The project file should open.");
		Require(model.Imports().size() == 1 && model.Imports()[0].resolved, "The same-directory resource import should resolve.");
		Require(model.Imports()[0].resolvedIds.size() == 1 && model.Imports()[0].resolvedIds[0] == sensorId,
			"The import should resolve the real visible resource element but not private members.");
	}

	void ImportsReportMissingResource()
	{
		ImportTestFiles const files(L"UveInvalidImportTests-");
		auto const& project = files.project;
		{ std::ofstream file(project); file << "package Project { private import Resource::*; }"; }
		std::wstring error;
		uve::SysMLModel model;
		Require(model.Open(project, error), "The project should open even when its resource is missing.");
		Require(model.Imports().size() == 1 && !model.Imports()[0].resolved && !model.Imports()[0].diagnostic.empty(),
			"A missing resource must be unresolved with a diagnostic.");
		Require(model.Imports()[0].diagnostic.find(L"Resource.sysml") != std::wstring::npos,
			"A missing-resource diagnostic should identify the attempted file.");
	}

	void ImportsReportInvalidResource()
	{
		ImportTestFiles const files(L"UveInvalidResourceTests-");
		auto const& project = files.project;
		auto const& resource = files.resource;
		{ std::ofstream file(project); file << "package Project { private import Resource::*; }"; }
		{ std::ofstream file(resource); file << "package Resource {"; }
		std::wstring error;
		uve::SysMLModel model;
		Require(model.Open(project, error), "The project should open even when its resource is malformed.");
		Require(model.Imports().size() == 1 && !model.Imports()[0].resolved && !model.Imports()[0].diagnostic.empty(),
			"A malformed resource must not be reported as resolved.");
		Require(model.Imports()[0].diagnostic.find(L"Resource.sysml") != std::wstring::npos,
			"An invalid-resource diagnostic should identify the attempted file.");
	}

	void ImportedElementEditSavesToOwningFile()
	{
		ImportTestFiles const files(L"UveImportedEditTests-");
		auto const& project = files.project;
		auto const& resource = files.resource;
		std::string const projectSource = "package Project { private import Resource::*; }";
		{ std::ofstream file(project); file << projectSource; }
		{ std::ofstream file(resource); file << "package Resource { part def Sensor; // preserve this comment\n}"; }
		std::wstring error;
		uve::SysMLModel resourceModel;
		Require(resourceModel.Open(resource, error), "The resource should open.");
		auto const sensorId = FindElement(resourceModel, uve::ModelElementKind::PartDefinition, L"Sensor").id;
		uve::SysMLModel projectModel;
		Require(projectModel.Open(project, error), "The project should open.");
		std::vector<std::pair<std::wstring, std::wstring>> idChanges;
		Require(projectModel.SetProperty(sensorId, L"name", L"Renamed", idChanges, error),
			"An imported element should be editable through the project model.");
		auto const saved = projectModel.Save(error);
		Require(saved, "Saving the project should save changes to their owning file: " + winrt::to_string(error));
		{ std::ifstream file(project); std::string contents((std::istreambuf_iterator<char>(file)), {});
			Require(contents == projectSource, "Editing a resource must preserve the project source."); }
		{ std::ifstream file(resource); std::string contents((std::istreambuf_iterator<char>(file)), {});
			Require(contents.find("part def Renamed;") != std::string::npos && contents.find("// preserve this comment") != std::string::npos,
				"The resource should contain the edit and preserve unrelated source."); }
	}

	void ImportedSaveRejectsExternalChangesWithoutLosingEdit()
	{
		ImportTestFiles const files(L"UveImportConflictTests-");
		{ std::ofstream file(files.project); file << "package Project { private import Resource::*; }"; }
		std::string const original = "package Resource { part def Sensor; }";
		{ std::ofstream file(files.resource); file << original; }
		uve::SysMLModel resourceModel, projectModel;
		std::wstring error;
		Require(resourceModel.Open(files.resource, error), "The resource should open.");
		auto const sensorId = FindElement(resourceModel, uve::ModelElementKind::PartDefinition, L"Sensor").id;
		Require(projectModel.Open(files.project, error), "The project should open.");
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		Require(projectModel.SetProperty(sensorId, L"name", L"Renamed", changes, error), "The resource edit should succeed.");
		std::string const external = "package Resource { part def External; }";
		{ std::ofstream file(files.resource); file << external; }
		Require(!projectModel.Save(error) && !error.empty(), "Saving must report an external modification conflict.");
		{ std::ifstream file(files.resource); std::string contents((std::istreambuf_iterator<char>(file)), {});
			Require(contents == external, "A conflicting external change must not be overwritten."); }
		{ std::ofstream file(files.resource); file << original; }
		auto const saved = projectModel.Save(error);
		Require(saved, "The unsaved edit should remain available after the conflict is resolved: " + winrt::to_string(error));
		{ std::ifstream file(files.resource); std::string contents((std::istreambuf_iterator<char>(file)), {});
			Require(contents.find("part def Renamed;") != std::string::npos, "The retained edit should be saved."); }
	}

	void ImportsRespectPackageVisibilityAndNearestScope()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Outer { private package Secret { part def Item; } package Client { private import Secret::Item; } } "
			L"package Other { private import Outer::Secret::Item; }");
		auto const& imports = model.Imports();
		Require(imports.size() == 2, "Both imports should be parsed.");
		Require(imports[0].resolved && imports[0].resolvedIds.size() == 1, "Import should find the nearest enclosing namespace.");
		Require(!imports[1].resolved && !imports[1].diagnostic.empty(), "A private package should prevent outside access to its members.");
	}

	void UnsupportedImportsAndReferencedPackageRenameAreSafe()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Library { package Nested; } package Client { private import Library::*::**; private import Library::Nested; }");
		Require(model.Imports().size() == 2 && !model.Imports()[0].resolved && !model.Imports()[0].diagnostic.empty(), "Unsupported recursive import should not be reported as resolved.");
		Require(model.Imports()[0].declaration == L"private import Library::*::**", "Unsupported import should retain its original declaration.");
		auto const id = FindElement(model, uve::ModelElementKind::Package, L"Library").id;
		auto const before = model.Source();
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		std::wstring error;
		Require(!model.SetProperty(id, L"name", L"Renamed", changes, error), "Renaming a referenced package must not break imports.");
		Require(model.Source() == before && !error.empty(), "Rejected rename must leave the source unchanged.");
	}

	void CreateViewpointsAndRoundTripViews()
	{
		uve::SysMLModel model;
		model.NewModel();
		std::wstring error;
		std::wstring viewId;
		for (auto const& rule : uve::BuiltinViewpoints())
		{
			Require(model.AddView(rule.kind, viewId, error), "Each built-in viewpoint must create a view.");
			Require(!viewId.empty() && model.Views().back().id == viewId, "Created view ID should identify the new view.");
		}
		Require(model.Views().size() == 4, "Four independent view usages should exist.");
		Require(model.Source().find(L"viewpoint def PartRelationshipsViewpoint;") != std::wstring::npos, "Built-in viewpoint definitions should be persisted in source.");
		auto const packagePos = model.Source().find(L"package UveViewpoints");
		Require(packagePos != std::wstring::npos && model.Source().find(L"package UveViewpoints", packagePos + 1) == std::wstring::npos, "Definitions should be inserted only once.");
		uve::SysMLModel reopened;
		reopened.LoadText(model.Source());
		Require(reopened.Views().size() == 4, "Views and their viewpoint types should survive reparse.");
		for (std::size_t i = 0; i < model.Views().size(); ++i)
			Require(reopened.Views()[i].id == model.Views()[i].id && reopened.Views()[i].viewpoint == model.Views()[i].viewpoint, "View identity and viewpoint should round-trip.");
	}

	void ViewUsageCanPrecedeBuiltinLibrary()
	{
		uve::SysMLModel model;
		model.NewModel();
		std::wstring viewId, error;
		Require(model.AddView(uve::ViewpointKind::StaticStructure, viewId, error), "A view should be created before reordering.");
		auto source = model.Source();
		auto const usageStart = source.find(L"    view View_1");
		Require(usageStart != std::wstring::npos, "Created view declaration should be present.");
		auto const usageEnd = source.find(L'\n', usageStart) + 1;
		Require(usageEnd > usageStart, "Created view declaration should end with a newline.");
		auto const usage = source.substr(usageStart, usageEnd - usageStart);
		source.erase(usageStart, usageEnd - usageStart);
		auto const libraryStart = source.find(L"    package UveViewpoints");
		Require(libraryStart != std::wstring::npos, "Built-in viewpoint package should be present.");
		source.insert(libraryStart, usage);

		uve::SysMLModel reopened;
		reopened.LoadText(source);
		Require(reopened.Views().size() == 1 && reopened.Views().front().id == viewId,
			"A view usage preceding the built-in package should still be recognized after reopening.");
	}

	void ViewDeclarationsRespectVisibility()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Library { private view def Hidden; protected viewpoint def PrivateVp; } "
			L"package Client { private import Library::Hidden; }");
		auto const& hidden = FindElement(model, uve::ModelElementKind::ViewDefinition, L"Hidden");
		auto const& viewpoint = FindElement(model, uve::ModelElementKind::ViewpointDefinition, L"PrivateVp");
		Require(hidden.visibility == L"private" && viewpoint.visibility == L"protected",
			"View and viewpoint declarations should retain their visibility modifiers.");
		Require(model.Imports().size() == 1 && !model.Imports().front().resolved,
			"Private view definitions should not resolve through imports outside their package.");
	}

	void ViewRulesSeparateStructureAndBehaviour()
	{
		auto const& structural = uve::RulesFor(uve::ViewpointKind::StaticStructure);
		auto const& activity = uve::RulesFor(uve::ViewpointKind::ActivityRelationships);
		auto const& behaviour = uve::RulesFor(uve::ViewpointKind::Behaviour);
		Require(uve::IncludesElement(structural, uve::ModelElementKind::PartUsage) && !uve::IncludesElement(structural, uve::ModelElementKind::ActionUsage), "Structure includes parts, not actions.");
		Require(structural.allowPart && !structural.allowActionFlow && !structural.includeFlows, "Structure exposes only supported structural tools.");
		Require(uve::IncludesElement(activity, uve::ModelElementKind::ActionUsage) && !uve::IncludesElement(activity, uve::ModelElementKind::PartUsage), "Activity relationships include actions, not parts.");
		Require(activity.allowActionFlow && activity.includeFlows && !activity.allowPart, "Activity exposes supported flow tools.");
		Require(uve::IncludesElement(behaviour, uve::ModelElementKind::ActionParameter) && behaviour.allowActionParameter, "Behaviour includes parameters and their tool.");
	}

	void ViewCreationRejectsConflictingLibrary()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { package UveViewpoints; }");
		auto const before = model.Source();
		std::wstring id, error;
		Require(!model.AddView(uve::ViewpointKind::Behaviour, id, error) && !error.empty(), "A conflicting library must be reported.");
		Require(model.Source() == before, "A rejected creation must not modify source.");
	}

	void ViewRenameAndBuiltinProtection()
	{
		uve::SysMLModel model;
		model.NewModel();
		std::wstring id, error;
		Require(model.AddView(uve::ViewpointKind::Behaviour, id, error), "View creation should succeed.");
		auto const libraryId = FindElement(model, uve::ModelElementKind::Package, L"UveViewpoints").id;
		Require(!model.AddPackage(libraryId, error), "The generated library must not be modified by the package tool.");
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		Require(model.SetProperty(id, L"name", L"BehaviourView", changes, error), "A view should be renameable.");
		Require(changes.size() == 1 && changes[0].first == id && model.Views().front().id == changes[0].second, "View rename should remap its ID.");
		Require(model.Views().front().name == L"BehaviourView", "The renamed view should remain linked to its viewpoint.");
	}

	void UnresolvedRelationshipsProduceDiagnostics()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { action def A { action start; first start then missing; flow f from start to unknown; } }");
		Require(model.Flows().empty(), "Unresolved endpoints should not produce invented edges.");
		Require(std::count_if(model.Diagnostics().begin(), model.Diagnostics().end(), [](std::wstring const& diagnostic)
			{ return diagnostic.find(L"Unresolved relationship:") == 0; }) == 2, "Unresolved successions and flows should be reported.");
	}

	void NestedActionRelationshipsUseInnermostScope()
	{
		uve::SysMLModel model;
		model.LoadText(L"action def Run { action nested { action source; action target; first source then target; } }");
		auto const& nested = FindElement(model, uve::ModelElementKind::ActionUsage, L"nested");
		auto const& source = FindElement(model, uve::ModelElementKind::ActionUsage, L"source");
		auto const& target = FindElement(model, uve::ModelElementKind::ActionUsage, L"target");
		Require(source.parentId == nested.id && target.parentId == nested.id, "Nested action usages should belong to the innermost action.");
		Require(model.Flows().size() == 1 && model.Flows().front().fromId == source.id && model.Flows().front().toId == target.id,
			"Relationship endpoints in a nested action should resolve to its child usages.");
		Require(std::none_of(model.Diagnostics().begin(), model.Diagnostics().end(), [](std::wstring const& diagnostic)
			{ return diagnostic.find(L"Unresolved relationship:") == 0; }), "A nested relationship should not produce an unresolved diagnostic.");
	}

	void ViewLayoutMigrationAndIsolation()
	{
		auto const dir = std::filesystem::temp_directory_path() / (L"UveViewTests-" + std::to_wstring(GetCurrentProcessId()));
		Require(std::filesystem::create_directory(dir), "Test directory should be new.");
		auto const modelPath = dir / L"model.sysml";
		auto const sidecar = dir / L"model.uveviews.json";
		{ std::ofstream file(sidecar); file << R"({"version":1,"elements":[{"id":"part:A","x":11,"y":22}]})"; }
		uve::ViewLayout layout;
		std::wstring error;
		Require(layout.Load(modelPath, error), "Version 1 layout should load.");
		Require(layout.Position(L"part:A", 0).x == 11, "Version 1 positions belong to the unfiltered view.");
		layout.SetActiveView(L"view:One");
		layout.SetPosition(L"part:A", { 100, 200 });
		layout.SetActiveView(L"view:Two");
		layout.SetPosition(L"part:A", { 300, 400 });
		Require(layout.Save(modelPath, error), "Migrated layout should save.");
		uve::ViewLayout reloaded;
		Require(reloaded.Load(modelPath, error), "Version 2 layout should reload.");
		Require(reloaded.ActiveView() == L"view:Two" && reloaded.Position(L"part:A", 0).x == 300, "Active view and its position should persist.");
		reloaded.SetActiveView(L"view:One");
		Require(reloaded.Position(L"part:A", 0).x == 100, "Each view should retain independent positions.");
		reloaded.RemapElementIds({ { L"part:A", L"part:B" }, { L"view:One", L"view:Renamed" } });
		Require(reloaded.ActiveView() == L"view:Renamed" && reloaded.Position(L"part:B", 0).x == 100, "Rename should preserve view and element layout.");
		reloaded.SetActiveView(L"");
		Require(reloaded.Position(L"part:B", 0).x == 11, "Rename should preserve migrated unfiltered layout.");
		uve::ViewLayout collision;
		collision.SetPosition(L"part:A", { 1, 0 });
		collision.SetPosition(L"part:B", { 2, 0 });
		collision.SetActiveView(L"view:Old");
		collision.SetPosition(L"part:A", { 3, 0 });
		collision.SetPosition(L"part:B", { 4, 0 });
		collision.SetActiveView(L"view:New");
		collision.SetPosition(L"part:A", { 5, 0 });
		collision.SetActiveView(L"view:Old");
		collision.RemapElementIds({ { L"part:A", L"part:B" }, { L"view:Old", L"view:New" } });
		Require(collision.ActiveView() == L"view:New" && collision.Position(L"part:B", 0).x == 4,
			"An existing destination position should be preserved during a rename.");
		collision.SetActiveView(L"view:Old");
		Require(collision.Position(L"part:B", 0).x == 5, "A colliding view layout should not be discarded.");
		collision.SetActiveView(L"");
		Require(collision.Position(L"part:B", 0).x == 2 && collision.Position(L"part:A", 0).x == 48,
			"Element collisions should preserve the existing destination in every view.");
		{ std::ofstream file(sidecar, std::ios::trunc); file << R"({"version":999,"elements":[]})"; }
		Require(!reloaded.Load(modelPath, error), "Unknown layout versions should be rejected.");
		Require(!reloaded.Save(modelPath, error), "Unknown layout versions must not be overwritten.");
		{ std::ifstream file(sidecar); std::string contents((std::istreambuf_iterator<char>(file)), {}); Require(contents.find("999") != std::string::npos, "Rejected layout must remain unchanged."); }
		std::filesystem::remove(sidecar);
		std::filesystem::remove(dir);
	}

	void ViewLayoutMigratesLegacyParameterIds()
	{
		auto const dir = std::filesystem::temp_directory_path() / (L"UveViewMigrationTests-" + std::to_wstring(GetCurrentProcessId()));
		Require(std::filesystem::create_directory(dir), "Test directory should be new.");
		auto const modelPath = dir / L"model.sysml";
		auto const sidecar = dir / L"model.uveviews.json";
		{ std::ofstream file(sidecar); file << R"({"version":1,"elements":[{"id":"action-parameter:Run.input_1","x":17,"y":29}]})"; }
		uve::ViewLayout layout;
		std::wstring error;
		Require(layout.Load(modelPath, error, { { L"action-parameter:Run.input_1", L"action-parameter:Demo.Run.input_1" } }),
			"Version 1 parameter layout should load.");
		Require(layout.Position(L"action-parameter:Demo.Run.input_1", 0).x == 17,
			"Legacy parameter positions should migrate to qualified model IDs.");
		std::filesystem::remove_all(dir);
	}

	void ViewLayoutMigratesNestedLegacyIdsInBothVersions()
	{
		auto const dir = std::filesystem::temp_directory_path() / (L"UveNestedViewMigrationTests-" + std::to_wstring(GetCurrentProcessId()));
		Require(std::filesystem::create_directory(dir), "Test directory should be new.");
		auto const modelPath = dir / L"model.sysml";
		auto const sidecar = dir / L"model.uveviews.json";
		std::vector<std::pair<std::wstring, std::wstring>> const mappings{
			{ L"action:Run.source", L"action:Run.nested.source" },
			{ L"part:Run.component", L"part:Run.nested.component" },
			{ L"part-definition:Run.Engine", L"part-definition:Run.nested.Engine" },
			{ L"action-parameter:Run.input", L"action-parameter:Run.nested.input" },
			{ L"part:Run.nested.stable", L"part:Run.nested.stable" }
		};
		auto verifyMigration = [&](std::string const& contents, bool version2)
		{
			{ std::ofstream file(sidecar, std::ios::trunc); file << contents; }
			uve::ViewLayout layout;
			std::wstring error;
			Require(layout.Load(modelPath, error, mappings), "Legacy nested-element IDs should migrate.");
			if (version2) Require(layout.ActiveView() == L"view:Main", "Version 2 active view should be preserved.");
			Require(layout.Position(L"action:Run.nested.source", 0).x == 110,
				"A saved destination position should not be replaced by its legacy position.");
			Require(layout.Position(L"part:Run.nested.component", 0).x == 20,
				"Legacy part-usage positions should migrate.");
			Require(layout.Position(L"part-definition:Run.nested.Engine", 0).x == 30,
				"Legacy part-definition positions should migrate.");
			Require(layout.Position(L"action-parameter:Run.nested.input", 0).x == 50,
				"Legacy action-parameter positions should migrate.");
			Require(layout.Position(L"part:Run.nested.stable", 0).x == 40,
				"Identity mappings should preserve their positions.");
			Require(layout.Position(L"action:Run.source", 0).x == 48,
				"Legacy IDs should no longer remain after migration.");
		};

		verifyMigration(R"({"version":1,"elements":[{"id":"action:Run.source","x":10,"y":1},{"id":"action:Run.nested.source","x":110,"y":2},{"id":"part:Run.component","x":20,"y":3},{"id":"part-definition:Run.Engine","x":30,"y":4},{"id":"action-parameter:Run.input","x":50,"y":6},{"id":"part:Run.nested.stable","x":40,"y":5}]})", false);
		verifyMigration(R"({"version":2,"activeView":"view:Main","views":[{"id":"view:Main","elements":[{"id":"action:Run.source","x":10,"y":1},{"id":"action:Run.nested.source","x":110,"y":2},{"id":"part:Run.component","x":20,"y":3},{"id":"part-definition:Run.Engine","x":30,"y":4},{"id":"action-parameter:Run.input","x":50,"y":6},{"id":"part:Run.nested.stable","x":40,"y":5}]}]})", true);
		std::filesystem::remove_all(dir);
	}

	void ViewLayoutProtectsOnlyRejectedSidecars()
	{
		auto const dir = std::filesystem::temp_directory_path() / (L"UveViewProtectionTests-" + std::to_wstring(GetCurrentProcessId()));
		Require(std::filesystem::create_directory(dir), "Test directory should be new.");
		auto const modelPath = dir / L"model.sysml";
		auto const sidecar = dir / L"model.uveviews.json";
		uve::ViewLayout layout;
		layout.SetPosition(L"part:A", { 11, 22 });
		{ std::ofstream file(sidecar); file << R"({"version":999,"elements":[]})"; }
		std::wstring error;
		Require(!layout.Load(modelPath, error), "Unsupported sidecars should be rejected.");
		Require(layout.Position(L"part:A", 0).x == 11, "Rejecting a sidecar should retain the current layout.");
		Require(!layout.Save(modelPath, error), "The rejected sidecar must not be overwritten at its original path.");
		auto const freshPath = dir / L"fresh.sysml";
		Require(layout.Save(freshPath, error), "A rejected sidecar should not prevent saving to a fresh destination.");

		auto const destinationPath = dir / L"destination.sysml";
		auto const destinationSidecar = dir / L"destination.uveviews.json";
		{ std::ofstream file(destinationSidecar); file << R"({"version":999,"elements":[]})"; }
		uve::ViewLayout valid;
		valid.SetPosition(L"part:B", { 33, 44 });
		Require(!valid.Save(destinationPath, error), "An existing unsupported destination sidecar must not be overwritten.");
		{ std::ifstream file(destinationSidecar); std::string contents((std::istreambuf_iterator<char>(file)), {}); Require(contents.find("999") != std::string::npos, "Rejected destination sidecar should remain unchanged."); }
		std::filesystem::remove_all(dir);
	}

	void RecentProjectsKeepFiveAndMoveDuplicatesToFront()
	{
		uve::RecentProjects projects;
		for (int i = 1; i <= 6; ++i)
		{
			auto name = L"Project " + std::to_wstring(i);
			auto location = std::filesystem::temp_directory_path() / (L"Project-" + std::to_wstring(i) + L".sysml");
			projects.Add(name, location);
		}

		Require(projects.Items().size() == 5, "Recent projects should retain at most five entries.");
		Require(projects.Items()[0].name == L"Project 6", "The most recently saved project should appear first.");

		auto duplicateLocation = std::filesystem::temp_directory_path() / L"Project-4.sysml";
		projects.Add(L"Project 4", duplicateLocation);
		Require(projects.Items().size() == 5, "Adding a duplicate should not increase the recent-project count.");
		Require(projects.Items()[0].name == L"Project 4", "A duplicate should move to the front.");
		Require(projects.Items()[1].name == L"Project 6", "Existing entries should remain ordered after the duplicate.");

		auto const dir = std::filesystem::temp_directory_path() / (L"UveRecentProjectsTests-" + std::to_wstring(GetCurrentProcessId()));
		std::filesystem::create_directories(dir);
		auto const file = dir / L"recent-projects.json";
		std::wstring error;
		Require(projects.Save(file, error), "Recent projects should be persisted.");
		uve::RecentProjects loaded;
		Require(loaded.Load(file, error), "Recent projects should load from persistence.");
		Require(loaded.Items().size() == projects.Items().size(), "Persisted recent-project count should round-trip.");
		Require(loaded.Items()[0].name == projects.Items()[0].name, "Persisted recent project name should round-trip.");
		Require(loaded.Items()[0].location == projects.Items()[0].location, "Persisted recent project location should round-trip.");
		std::filesystem::remove_all(dir);
	}

	void ProjectWorkspaceCreatesCompatibleFilesAndMetadata()
	{
		auto const dir = std::filesystem::temp_directory_path() / (L"UveProjectWorkspaceTests-" + std::to_wstring(GetCurrentProcessId()));
		std::filesystem::create_directories(dir);
		std::wstring error;
		uve::SysMLModel model;
		model.NewModel();
		auto const mainModel = dir / L"Architecture.sysml";
		Require(model.Save(mainModel, error), "The main SysML file should save in the project workspace.");
		uve::SysMLModel views;
		views.NewModel();
		auto const viewsFile = dir / L"ViewsAndViewpoints.sysml";
		Require(views.Save(viewsFile, error), "The views companion should save in the project workspace.");
		uve::ViewLayout layout;
		Require(layout.Save(mainModel, error), "The layout sidecar should save in the project workspace.");

		uve::ProjectWorkspaceMetadata metadata;
		Require(metadata.Save(dir, L"Architecture", mainModel.filename(), error),
			"Project workspace metadata should be created.");
		uve::ProjectWorkspaceMetadata loaded;
		Require(loaded.Load(dir, error), "Project workspace metadata should load.");
		Require(loaded.name == L"Architecture", "Project metadata name should round-trip.");
		Require(loaded.mainModel == L"Architecture.sysml", "Project metadata should reference the main SysML file.");
		Require(loaded.viewCompanion == L"ViewsAndViewpoints.sysml", "Project metadata should reference the companion file.");
		Require(loaded.layout == L"Architecture.uveviews.json", "Project metadata should reference the layout sidecar.");
		Require(loaded.MainModelPath(dir) == mainModel, "Project metadata should resolve the main model path.");
		std::filesystem::remove_all(dir);
	}

	void CreateNewWorkspaceCreatesAndResolvesLinkedSysMLFiles()
	{
		ImportTestFiles const files(L"UveNewWorkspaceTests-");
		std::filesystem::remove(files.project);
		std::filesystem::remove(files.resource);
		std::filesystem::remove(files.dir);
		auto const directory = files.dir;
		auto const parent = directory.parent_path();
		std::filesystem::path mainPath;
		std::wstring error;
		Require(uve::CreateNewProjectWorkspace(directory, L"New project", mainPath, error),
			"New workspace should be created: " + std::string(error.begin(), error.end()));
		Require(mainPath == directory / (directory.filename().wstring() + L".sysml"), "The main file should use the workspace name.");
		auto const structurePath = directory / L"Structure.sysml";
		auto const viewsPath = directory / L"ViewsAndViewpoints.sysml";
		auto const layoutPath = directory / (directory.filename().wstring() + L".uveviews.json");
		Require(std::filesystem::exists(mainPath) && std::filesystem::exists(structurePath) &&
			std::filesystem::exists(viewsPath) && std::filesystem::exists(layoutPath) &&
			std::filesystem::exists(directory / L".uveproject.json"), "All new project files should exist.");
		uve::SysMLModel project;
		Require(project.Open(mainPath, error), "The generated project SysML should open.");
		Require(project.Imports().size() == 1 && project.Imports()[0].resolved &&
			project.Imports()[0].target == L"ViewsAndViewpoints" &&
			project.Imports()[0].sourcePath == viewsPath, "The project should resolve its same-directory views file.");
		uve::SysMLModel views;
		Require(views.Open(viewsPath, error), "The generated views SysML should open.");
		Require(views.Views().size() == 1 && views.Views()[0].name == L"StructureView",
			"A structure view should be created and linked.");
		Require(views.Imports().size() == 1 && views.Imports()[0].resolved &&
			views.Imports()[0].target == L"Structure" && views.Imports()[0].sourcePath == structurePath,
			"The views file should resolve its same-directory structure file.");
		auto const viewsRoot = std::find_if(views.Elements().begin(), views.Elements().end(), [](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::Package && element.parentId.empty() && element.name == L"ViewsAndViewpoints"; });
		auto const importedStructureRoot = std::find_if(views.Elements().begin(), views.Elements().end(),
			[&](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::Package && element.name == L"Structure" &&
				element.sourcePath == structurePath && viewsRoot != views.Elements().end() && element.parentId == viewsRoot->id; });
		Require(viewsRoot != views.Elements().end() && importedStructureRoot != views.Elements().end(),
			"The imported structure package should remain visible beneath the views root.");
		auto const importedStructureName = importedStructureRoot->qualifiedName;
		std::wstring mirroredPackageId;
		Require(views.EnsurePackagePath(importedStructureName, mirroredPackageId, error),
			"Views should support a package path matching the imported structure package.");
		std::wstring repeatedPackageId;
		Require(views.EnsurePackagePath(importedStructureName, repeatedPackageId, error) &&
			repeatedPackageId == mirroredPackageId,
			"Repeating package-path creation should reuse the existing package.");
		std::wstring nestedViewId;
		Require(views.AddView(mirroredPackageId, L"StructureDetails", uve::ViewpointKind::StaticStructure, nestedViewId, error) &&
			views.Save(error), "A view should be creatable and saved below the imported structure package.");
		Require(views.Open(viewsPath, error) && views.Imports().size() == 1 && views.Imports()[0].resolved &&
			views.Views().size() == 2, "Saving the nested view should preserve the views root and its structure import.");
		uve::ViewLayout layout;
		Require(layout.Load(mainPath, error) && layout.ActiveView() == views.Views()[0].id,
			"The layout should select the generated structure view.");

		uve::SysMLModel structure;
		Require(structure.Open(structurePath, error) && structure.AddPart(), "The structure file should be independently editable.");
		Require(structure.Save(error), "The structure file should save.");
		Require(project.Open(mainPath, error), "The project should reload its updated structure file.");
		auto const component = std::find_if(project.Elements().begin(), project.Elements().end(), [](uve::ModelElement const& element)
			{ return element.kind == uve::ModelElementKind::PartDefinition && element.name == L"Component_1"; });
		Require(component != project.Elements().end() && component->sourcePath == structurePath,
			"The imported structure element should retain its owning source path.");
		std::vector<std::pair<std::wstring, std::wstring>> idChanges;
		Require(project.SetProperty(component->id, L"abstract", L"true", idChanges, error),
			"The project model should allow editing an imported structure element.");
		Require(project.Save(error), "Saving the project should persist the imported structure edit.");
		{ std::ifstream input(structurePath); std::string source((std::istreambuf_iterator<char>(input)), {});
			Require(source.find("abstract part def Component_1") != std::string::npos, "The structure owner file should contain the edit."); }
		{ std::ifstream input(mainPath); std::string source((std::istreambuf_iterator<char>(input)), {});
			Require(source.find("private import ViewsAndViewpoints::*;") != std::string::npos,
				"The project should retain its views link."); }
		{ std::ifstream input(viewsPath); std::string source((std::istreambuf_iterator<char>(input)), {});
			Require(source.find("private import Structure::*;") != std::string::npos,
				"The views file should retain its structure link."); }
		std::error_code cleanupError;
		std::filesystem::remove_all(directory, cleanupError);
		Require(!cleanupError, "Test workspace cleanup should succeed.");
	}

	void NewWorkspaceAcceptsEmptyDirectoryAndPreservesNonempty()
	{
		ImportTestFiles const files(L"UveWorkspaceSafetyTests-");
		std::filesystem::remove(files.project);
		std::filesystem::remove(files.resource);
		std::filesystem::remove(files.dir);
		auto const emptyDirectory = files.dir;
		Require(std::filesystem::create_directory(emptyDirectory), "The empty destination should be created.");
		std::filesystem::path mainPath;
		std::wstring error;
		auto const created = uve::CreateNewProjectWorkspace(emptyDirectory, L"Empty", mainPath, error);
		Require(created, "An existing empty directory should be accepted: " + std::string(error.begin(), error.end()));
		std::error_code cleanupError;
		std::filesystem::remove_all(emptyDirectory, cleanupError);
		Require(!cleanupError, "The empty-directory test workspace should be cleaned up.");

		auto const nonemptyDirectory = files.dir;
		Require(std::filesystem::create_directory(nonemptyDirectory), "The nonempty destination should be created.");
		auto const marker = nonemptyDirectory / L"keep.txt";
		{ std::ofstream output(marker); output << "preserve"; }
		mainPath = nonemptyDirectory / L"stale.sysml";
		error.clear();
		Require(!uve::CreateNewProjectWorkspace(nonemptyDirectory, L"Rejected", mainPath, error) && !error.empty() &&
			mainPath.empty(), "A nonempty directory should be rejected with an error and no output path.");
		Require(std::filesystem::exists(marker) && !std::filesystem::exists(nonemptyDirectory / L"Structure.sysml"),
			"Rejecting a nonempty directory must preserve existing data and create no project files.");
		std::filesystem::remove_all(nonemptyDirectory, cleanupError);
		Require(!cleanupError, "The nonempty-directory test workspace should be cleaned up.");

		auto const fileDestination = files.dir;
		{ std::ofstream output(fileDestination); output << "preserve"; }
		error.clear();
		Require(!uve::CreateNewProjectWorkspace(fileDestination, L"Rejected", mainPath, error) && !error.empty(),
			"A file selected as the destination should be rejected.");
		{ std::ifstream input(fileDestination); std::string contents((std::istreambuf_iterator<char>(input)), {});
			Require(contents == "preserve", "Rejecting a file destination must leave it unchanged."); }
		std::filesystem::remove(fileDestination);

		auto const missingParent = files.dir.parent_path() / (files.dir.filename().wstring() + L"-missing-parent");
		auto const uncreatableDestination = missingParent / L"Project";
		std::filesystem::remove_all(missingParent);
		mainPath = uncreatableDestination / L"stale.sysml";
		error.clear();
		Require(!uve::CreateNewProjectWorkspace(uncreatableDestination, L"Rejected", mainPath, error) &&
			!error.empty() && mainPath.empty(), "A destination with a missing parent should fail with an error and no output path.");
		Require(!std::filesystem::exists(missingParent), "A failed destination creation should not create missing ancestors.");
	}

	void SaveNewDoesNotOverwriteExistingFile()
	{
		ImportTestFiles const files(L"UveExclusiveCreateTests-");
		{ std::ofstream output(files.project); output << "preserve"; }
		uve::SysMLModel model;
		model.NewModel();
		std::wstring error;
		Require(!model.SaveNew(files.project, error) && !error.empty(), "SaveNew should reject an existing file.");
		{ std::ifstream input(files.project); std::string contents((std::istreambuf_iterator<char>(input)), {});
			Require(contents == "preserve", "Exclusive file creation must preserve existing content."); }
	}

	void ParserReportsUnbalancedBraces()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Broken {");
		Require(!model.Diagnostics().empty(), "Unclosed package should produce a diagnostic.");
	}

	void AddPartCreatesDefinitionAndUsage()
	{
		uve::SysMLModel model;
		model.NewModel();
		Require(model.AddPart(), "AddPart should succeed.");
		FindElement(model, uve::ModelElementKind::PartDefinition, L"Component_1");
		FindElement(model, uve::ModelElementKind::PartUsage, L"part_1");
		Require(model.AddPart(), "Adding a second part should succeed.");
		FindElement(model, uve::ModelElementKind::PartDefinition, L"Component_2");
	}

	void AddActionFlowCreatesOrderedSteps()
	{
		uve::SysMLModel model;
		model.NewModel();
		Require(model.AddActionFlow(), "AddActionFlow should succeed.");
		FindElement(model, uve::ModelElementKind::ActionDefinition, L"Behavior_1");
		FindElement(model, uve::ModelElementKind::ActionUsage, L"Start");
		FindElement(model, uve::ModelElementKind::ActionUsage, L"Finish");
		Require(model.Flows().size() == 1, "Generated action flow should contain one ordered succession.");
		Require(model.Flows().front().kind == L"succession", "Ordered steps should be represented as a succession flow.");
	}

	std::wstring UniqueId(uve::ModelElement const& element)
	{
		auto const property = std::find_if(element.properties.begin(), element.properties.end(), [](uve::ModelProperty const& item) { return item.key == L"uniqueID"; });
		Require(property != element.properties.end() && !property->editable, "Identity must be a read-only property.");
		return property->value;
	}

	void CreatedIdentityPersistsAndIsDistinct()
	{
		uve::SysMLModel model;
		model.NewModel();
		Require(model.AddPart() && model.AddActionFlow(), "Elements should be created.");
		std::wstring error;
		Require(model.AddPackage(model.Elements().front().id, error), "A nested package should be created.");
		std::vector<std::wstring> ids;
		for (auto const& element : model.Elements())
		{
			if (element.inherited) continue;
			auto const id = UniqueId(element);
			Require(id.size() == 36 && std::find(ids.begin(), ids.end(), id) == ids.end(), "Created elements must have distinct GUIDs.");
			ids.push_back(id);
		}
		auto const original = UniqueId(FindElement(model, uve::ModelElementKind::PartDefinition, L"Component_1"));
		auto const oldId = FindElement(model, uve::ModelElementKind::PartDefinition, L"Component_1").id;
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		Require(model.SetProperty(oldId, L"name", L"Motor", changes, error), "Definition should be renameable.");
		Require(UniqueId(FindElement(model, uve::ModelElementKind::PartDefinition, L"Motor")) == original, "Rename must preserve metadata.");
		auto const path = std::filesystem::temp_directory_path() / (L"UveIdentity-" + std::to_wstring(GetCurrentProcessId()) + L".sysml");
		Require(model.Save(path, error), "Model with identities should save.");
		uve::SysMLModel reopened;
		Require(reopened.Open(path, error), "Model with identities should reopen.");
		Require(UniqueId(FindElement(reopened, uve::ModelElementKind::PartDefinition, L"Motor")) == original, "Identity must persist on disk.");
		std::filesystem::remove(path);
	}

	void IdentityDiagnosticsAndOwnership()
	{
		std::wstring const guid = L"12345678-1234-1234-1234-123456789abc";
		std::wstring const metadata = L"@UveElementIdentity { uniqueID = \"" + guid + L"\"; }";
		std::wstring const source = L"package Root { part def Parent { " + metadata +
			L" port child; interface link { @UveElementIdentity { uniqueID = \"bad\"; } } } "
			L"part other { @UveElementIdentity { uniqueID = \"12345678-1234-1234-1234-123456789ABC\"; } } }";
		uve::SysMLModel model;
		model.LoadText(source);
		auto const& parent = FindElement(model, uve::ModelElementKind::PartDefinition, L"Parent");
		auto const& child = FindElement(model, uve::ModelElementKind::PortUsage, L"child");
		auto const& link = FindElement(model, uve::ModelElementKind::InterfaceUsage, L"link");
		Require(child.parentId == parent.id && link.parentId == parent.id, "Ports and interfaces must have their direct owner.");
		Require(UniqueId(parent) == guid && UniqueId(child) == L"(missing)" && UniqueId(link) == L"(invalid)", "Only directly owned metadata should be read.");
		Require(std::any_of(model.Diagnostics().begin(), model.Diagnostics().end(), [](std::wstring const& item) { return item.find(L"Duplicate uniqueID:") == 0; }), "Duplicate IDs must be diagnosed case-insensitively.");
		Require(model.Source() == source, "Parsing must not add IDs to existing elements.");
	}

	void IdentityDefinitionConflictsAreSafe()
	{
		uve::SysMLModel model;
		model.LoadText(L"metadata def UveElementIdentity; package Root {}");
		auto const before = model.Source();
		std::wstring error;
		Require(!model.AddPart() && !model.AddActionFlow() && !model.AddPackage(model.Elements().front().id, error), "Conflicting metadata must block creation.");
		Require(model.Source() == before && !error.empty(), "Conflict must not change source.");
		uve::SysMLModel shadowed;
		shadowed.NewModel();
		shadowed.LoadText(shadowed.Source() + L"metadata def UveElementIdentity;");
		auto const shadowedSource = shadowed.Source();
		Require(!shadowed.AddPart() && shadowed.Source() == shadowedSource, "A later conflicting definition must block creation.");
	}

	void IdentityMetadataErrorsAndPortDefinitions()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { port def Socket; interface def Connector; "
			L"part def Outer { port def InnerPort; interface innerInterface; } "
			L"part broken { @UveElementIdentity { uniqueID = \"not-a-guid\"; } } "
			L"part repeated { @UveElementIdentity { uniqueID = \"12345678-1234-1234-1234-123456789abc\"; } "
			L"@UveElementIdentity { uniqueID = \"12345678-1234-1234-1234-123456789abc\"; } } }");
		FindElement(model, uve::ModelElementKind::PortDefinition, L"Socket");
		FindElement(model, uve::ModelElementKind::InterfaceDefinition, L"Connector");
		auto const& outer = FindElement(model, uve::ModelElementKind::PartDefinition, L"Outer");
		Require(FindElement(model, uve::ModelElementKind::PortDefinition, L"InnerPort").parentId == outer.id, "Nested port definition should have its direct owner.");
		Require(FindElement(model, uve::ModelElementKind::InterfaceUsage, L"innerInterface").parentId == outer.id, "Nested interface should have its direct owner.");
		Require(UniqueId(FindElement(model, uve::ModelElementKind::PartUsage, L"broken")) == L"(invalid)", "Malformed GUID should not be accepted.");
		Require(UniqueId(FindElement(model, uve::ModelElementKind::PartUsage, L"repeated")) == L"(invalid)", "Repeated metadata should not be accepted.");
	}

	void OwnedPortsAndInterfaces()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { part def Device; action def Run {} }");
		std::wstring error;
		auto const part = FindElement(model, uve::ModelElementKind::PartDefinition, L"Device").id;
		auto const action = FindElement(model, uve::ModelElementKind::ActionDefinition, L"Run").id;
		Require(model.CreatePort(part, error) && model.CreatePort(part, error) && model.CreatePort(action, error), "Ports should be created under both kinds of definition.");
		auto const first = FindElement(model, uve::ModelElementKind::PortUsage, L"port_1").id;
		auto const second = FindElement(model, uve::ModelElementKind::PortUsage, L"port_2").id;
		auto const third = FindElement(model, uve::ModelElementKind::PortUsage, L"port_3").id;
		Require(FindElement(model, uve::ModelElementKind::PortUsage, L"port_1").parentId == part, "Port should be directly owned.");
		Require(UniqueId(FindElement(model, uve::ModelElementKind::PortUsage, L"port_1")).size() == 36, "New port has identity.");
		auto const before = model.Source();
		Require(!model.AddInterface(first, third, error) && model.Source() == before, "Ports without a common definition must not connect.");
		Require(!model.AddInterface(first, first, error) && model.Source() == before, "A port cannot connect to itself.");
		Require(model.AddInterface(first, second, error), "Two owned ports should connect.");
		Require(model.Interfaces().size() == 1 && model.Interfaces()[0].fromId == first && model.Interfaces()[0].toId == second, "Interface endpoints must resolve.");
		auto const& connection = FindElement(model, uve::ModelElementKind::InterfaceUsage, L"interface_1");
		Require(connection.parentId == part && UniqueId(connection).size() == 36, "Interface should be owned and have identity.");
		uve::SysMLModel reopened;
		reopened.LoadText(model.Source());
		Require(reopened.Interfaces().size() == 1 && reopened.Interfaces()[0].fromId == first && reopened.Interfaces()[0].toId == second, "Connections must survive reopening.");
	}

	void CreatePortOnTypedUsage()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { part def Device; part instance : Device; action def Run; action use : Run; part unresolved : External; }");
		std::wstring error;
		auto const instance = FindElement(model, uve::ModelElementKind::PartUsage, L"instance").id;
		auto const use = FindElement(model, uve::ModelElementKind::ActionUsage, L"use").id;
		auto const device = FindElement(model, uve::ModelElementKind::PartDefinition, L"Device").id;
		auto const run = FindElement(model, uve::ModelElementKind::ActionDefinition, L"Run").id;
		Require(model.CreatePort(instance, error) && model.CreatePort(use, error), "Ports on typed usages should update their definition.");
		Require(FindElement(model, uve::ModelElementKind::PortUsage, L"port_1").parentId == device && FindElement(model, uve::ModelElementKind::PortUsage, L"port_2").parentId == run, "Created ports belong to the definitions.");
		auto const before = model.Source();
		Require(!model.CreatePort(FindElement(model, uve::ModelElementKind::PartUsage, L"unresolved").id, error) && model.Source() == before, "External types must not be changed or guessed.");
	}

	void ConnectInheritedPorts()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { part def Device { port signal; } part def Assembly { part left : Device; part right : Device; } }");
		auto const left = FindElement(model, uve::ModelElementKind::PartUsage, L"left").id;
		auto const right = FindElement(model, uve::ModelElementKind::PartUsage, L"right").id;
		auto portFor = [&model](std::wstring const& owner)
		{
			auto const port = std::find_if(model.Elements().begin(), model.Elements().end(), [&owner](uve::ModelElement const& item)
				{ return item.parentId == owner && item.kind == uve::ModelElementKind::PortUsage && item.name == L"signal"; });
			Require(port != model.Elements().end() && port->inherited, "Typed usages should expose their inherited ports.");
			return port->id;
		};
		auto const leftPort = portFor(left);
		auto const rightPort = portFor(right);
		std::wstring error;
		Require(model.AddInterface(leftPort, rightPort, error), "Ports on sibling usages should connect.");
		Require(model.Source().find(L"connect left.signal to right.signal") != std::wstring::npos, "Interface must retain the usage-qualified endpoints.");
		uve::SysMLModel reopened;
		reopened.LoadText(model.Source());
		Require(reopened.Interfaces().size() == 1 && reopened.Interfaces()[0].fromId == leftPort && reopened.Interfaces()[0].toId == rightPort, "Inherited endpoints should resolve after reload.");
	}

	void MoveAndInstantiateDefinitions()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { package One { part def Engine; } package Two; }");
		auto const engine = FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine").id;
		auto const two = FindElement(model, uve::ModelElementKind::Package, L"Two").id;
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		std::wstring error;
		Require(model.MoveElement(engine, two, changes, error), "Unreferenced definition should move.");
		Require(changes.size() == 1 && FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine").parentId == two, "Move must update ownership and ID remapping.");
		auto const movedId = changes[0].second;
		std::wstring created;
		Require(model.InstantiateDefinition(movedId, created, error), "Definition should instantiate.");
		Require(!created.empty() && FindElement(model, uve::ModelElementKind::PartUsage, L"Engine_1").parentId == two, "New usage should be in the definition's owner.");
		auto const before = model.Source();
		Require(!model.MoveElement(movedId, FindElement(model, uve::ModelElementKind::Package, L"One").id, changes, error) && model.Source() == before, "Referenced definitions must not move.");
	}

	void CreateToolsInSelectedPackageAndInstantiatePort()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { port def Socket; package Nested; part def Device; part device : Device; }");
		auto const package = FindElement(model, uve::ModelElementKind::Package, L"Nested").id;
		std::wstring error;
		Require(model.AddToPackage(package, false, error) && model.AddToPackage(package, true, error), "Toolbox elements should be created in the target package.");
		Require(FindElement(model, uve::ModelElementKind::PartDefinition, L"Component_1").parentId == package, "Part definition should be inside the target package.");
		Require(FindElement(model, uve::ModelElementKind::ActionDefinition, L"Behavior_1").parentId == package, "Action definition should be inside the target package.");
		auto const socket = FindElement(model, uve::ModelElementKind::PortDefinition, L"Socket").id;
		auto const device = FindElement(model, uve::ModelElementKind::PartUsage, L"device").id;
		std::wstring created;
		Require(model.InstantiatePortDefinition(socket, device, created, error), "Port definition should instantiate on a typed part.");
		auto const& port = FindElement(model, uve::ModelElementKind::PortUsage, L"Socket_1");
		Require(port.id == created && port.parentId == FindElement(model, uve::ModelElementKind::PartDefinition, L"Device").id, "Typed port should be declared on the part definition.");
		Require(model.Source().find(L"port Socket_1 : Socket") != std::wstring::npos, "Port usage should refer to its definition.");
	}

	void DropCommandsKeepUiIndependent()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { package One { part def Engine; } package Two; }");
		auto const engine = FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine").id;
		auto const two = FindElement(model, uve::ModelElementKind::Package, L"Two").id;
		auto const original = model.Source();
		auto rejected = uve::ApplyDrop(model, { uve::DropKind::Tree, engine, L"", true, std::nullopt });
		Require(!rejected.success && !rejected.error.empty() && model.Source() == original, "A diagram drop without a view must not edit the model.");
		rejected = uve::ApplyDrop(model, { uve::DropKind::Tree, engine, L"", true, uve::ViewpointKind::Behaviour });
		Require(!rejected.success && model.Source() == original, "A view must reject definitions outside its rules.");
		auto moved = uve::ApplyDrop(model, { uve::DropKind::Tree, engine, two, false, std::nullopt });
		Require(moved.success && moved.idChanges.size() == 1 && moved.idChanges[0].first == engine, "Tree moves must return ID remappings.");
		auto created = uve::ApplyDrop(model, { uve::DropKind::Tree, moved.idChanges[0].second, L"", true, uve::ViewpointKind::StaticStructure });
		Require(created.success && !created.createdId.empty() && FindElement(model, uve::ModelElementKind::PartUsage, L"Engine_1").id == created.createdId, "A view drop must return the instantiated element ID.");
	}

	void DropCommandsApplyPortViewPolicy()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Root { part def Device { port left; port right; } }");
		auto const left = FindElement(model, uve::ModelElementKind::PortUsage, L"left").id;
		auto const right = FindElement(model, uve::ModelElementKind::PortUsage, L"right").id;
		auto const before = model.Source();
		auto rejected = uve::ApplyDrop(model, { uve::DropKind::PortLink, left, right, true, uve::ViewpointKind::PartRelationships });
		Require(!rejected.success && !rejected.error.empty() && model.Source() == before, "A relationship view must reject port connections.");
		auto connected = uve::ApplyDrop(model, { uve::DropKind::PortLink, left, right, true, uve::ViewpointKind::StaticStructure });
		Require(connected.success && model.Interfaces().size() == 1, "A structure view must create the requested connection.");
	}

	void AddActionParameterRequiresAndUsesSelectedAction()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Demo { action def Run { action step; } }");
		Require(!model.AddActionParameter(L"missing"), "Unknown action should reject parameter creation.");
		auto const action = FindElement(model, uve::ModelElementKind::ActionDefinition, L"Run");
		Require(model.AddActionParameter(action.id), "Valid action should accept a parameter.");
		auto const& parameter = FindElement(model, uve::ModelElementKind::ActionParameter, L"input_1");
		Require(parameter.parentId == action.id, "Created parameter should belong to selected action.");
		Require(model.Source().find(L"in item input_1;") != std::wstring::npos, "Created parameter should be added to SysML source.");
	}

	void AddParameterKeepsActionSyntaxAndIdentity()
	{
		uve::SysMLModel model;
		model.NewModel();
		Require(model.AddActionFlow(), "Action flow should be created.");
		auto const& step = FindElement(model, uve::ModelElementKind::ActionUsage, L"Start");
		auto const stepId = step.id;
		auto const identity = UniqueId(step);
		Require(model.AddActionParameter(stepId), "Parameter should be added to an action usage body.");
		Require(UniqueId(FindElement(model, uve::ModelElementKind::ActionUsage, L"Start")) == identity, "Adding a parameter must preserve action identity.");
		Require(FindElement(model, uve::ModelElementKind::ActionParameter, L"input_1").parentId == stepId, "Parameter should belong to the selected step.");
		Require(model.Flows().size() == 1, "Adding a parameter must preserve the succession.");
		model.LoadText(L"action def Run { action step; }");
		auto const id = FindElement(model, uve::ModelElementKind::ActionUsage, L"step").id;
		Require(model.AddActionParameter(id), "A semicolon action should be converted to a body.");
		Require(FindElement(model, uve::ModelElementKind::ActionParameter, L"input_1").parentId == id, "Parameter should belong to the converted action.");
	}

	void ParserRecognizesFlowMessageAndSuccession()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Demo { action def Run { action source; action target; flow transfer from source to target; message of Signal from source to target; succession flow ordered from source to target; } }");
		Require(model.Flows().size() == 3, "Parser should recognize flow, message, and succession flow declarations.");
		Require(model.Flows()[0].kind == L"flow", "Flow kind should be retained.");
		Require(model.Flows()[1].kind == L"message" && model.Flows()[1].payload == L"Signal", "Message payload should be retained.");
		Require(model.Flows()[2].kind == L"succession-flow", "Succession flow kind should be retained.");
	}

	void SetPropertyEditsNameAndReportsIdChange()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Demo { part def Engine; }");
		auto const& element = FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine");
		auto const oldId = element.id;
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		std::wstring error;
		Require(model.SetProperty(oldId, L"name", L"Motor", changes, error), "Valid name edit should succeed.");
		Require(FindElement(model, uve::ModelElementKind::PartDefinition, L"Motor").name == L"Motor", "Renamed element should be re-parsed.");
		Require(changes.size() == 1 && changes.front().first == oldId, "Name edit should return old-to-new element ID mapping.");
	}

	void SetPropertyRejectsInvalidNameAndType()
	{
		uve::SysMLModel model;
		model.LoadText(L"package Demo { part def Engine; part engine : Engine; }");
		auto const& definition = FindElement(model, uve::ModelElementKind::PartDefinition, L"Engine");
		std::vector<std::pair<std::wstring, std::wstring>> changes;
		std::wstring error;
		Require(!model.SetProperty(definition.id, L"name", L"not a name", changes, error), "Invalid SysML identifier should be rejected.");
		Require(!error.empty(), "Rejected edit should explain the error.");
		auto const& usage = FindElement(model, uve::ModelElementKind::PartUsage, L"engine");
		error.clear();
		Require(!model.SetProperty(usage.id, L"type", L"bad::", changes, error), "Malformed qualified type should be rejected.");
	}

	void SaveAndOpenRoundTripUtf8()
	{
		auto const path = std::filesystem::temp_directory_path() / L"UveSysML2ModelTests.sysml";
		uve::SysMLModel source;
		source.LoadText(L"package Demo { part def Cafe; /* Caf\u00e9 */ }");
		std::wstring error;
		Require(source.Save(path, error), "Saving valid UTF-8 SysML source should succeed.");
		std::ifstream saved(path, std::ios::binary);
		std::string const bytes((std::istreambuf_iterator<char>(saved)), std::istreambuf_iterator<char>());
		Require(bytes.find("Caf\xc3\xa9") != std::string::npos, "The file should encode non-ASCII text as UTF-8.");
		saved.close();
		uve::SysMLModel loaded;
		Require(loaded.Open(path, error), "Opening saved SysML source should succeed.");
		Require(loaded.Source() == source.Source(), "Saved and reopened source should match.");
		FindElement(loaded, uve::ModelElementKind::PartDefinition, L"Cafe");
		std::filesystem::remove(path);
	}

	void OpenRejectsInvalidUtf8WithoutChangingModel()
	{
		auto const path = std::filesystem::temp_directory_path() / L"UveSysML2-invalid-utf8.sysml";
		{
			std::ofstream output(path, std::ios::binary);
			output.write("\xc3\x28", 2);
		}
		uve::SysMLModel model;
		model.NewModel();
		auto const before = model.Source();
		std::wstring error;
		Require(!model.Open(path, error) && !error.empty(), "Invalid UTF-8 must report an error.");
		Require(model.Source() == before && model.Path().empty(), "Failed decoding must leave the open model unchanged.");
		std::filesystem::remove(path);
	}

	void SaveRejectsUnwritablePath()
	{
		uve::SysMLModel model;
		model.NewModel();
		std::wstring error;
		auto const path = std::filesystem::temp_directory_path() / L"UveSysML2-missing-parent" / L"model.sysml";
		Require(!model.Save(path, error), "Save should fail when the parent directory does not exist.");
		Require(!error.empty(), "Save failure should explain the error.");
	}
}

int main()
{
	winrt::init_apartment();
	std::vector<Test> const tests{
		{ "NewModelHasRootPackage", NewModelHasRootPackage },
		{ "ParserRecognizesPartsActionsAndOwnedParameters", ParserRecognizesPartsActionsAndOwnedParameters },
		{ "ParserRecognizesNestedPackages", ParserRecognizesNestedPackages },
		{ "PackageCreationAndRename", PackageCreationAndRename },
		{ "ImportsResolveVisibleMembersInOpenFile", ImportsResolveVisibleMembersInOpenFile },
		{ "ImportsResolveSameDirectoryResource", ImportsResolveSameDirectoryResource },
		{ "ImportsReportMissingResource", ImportsReportMissingResource },
		{ "ImportsReportInvalidResource", ImportsReportInvalidResource },
		{ "ImportedElementEditSavesToOwningFile", ImportedElementEditSavesToOwningFile },
		{ "ImportedSaveRejectsExternalChangesWithoutLosingEdit", ImportedSaveRejectsExternalChangesWithoutLosingEdit },
		{ "ImportsRespectPackageVisibilityAndNearestScope", ImportsRespectPackageVisibilityAndNearestScope },
		{ "UnsupportedImportsAndReferencedPackageRenameAreSafe", UnsupportedImportsAndReferencedPackageRenameAreSafe },
		{ "ProjectManagementRequirementsAreExposedFromSysMLFixture", ProjectManagementRequirementsAreExposedFromSysMLFixture },
		{ "ProjectEntryPointResolvesRequirementsAndSystemElement", ProjectEntryPointResolvesRequirementsAndSystemElement },
		{ "CreateViewpointsAndRoundTripViews", CreateViewpointsAndRoundTripViews },
		{ "NamedViewIsAddedToSelectedPackage", NamedViewIsAddedToSelectedPackage },
		{ "NamedViewRejectsInvalidPackageAndName", NamedViewRejectsInvalidPackageAndName },
		{ "CompanionViewPackagePathRoundTrips", CompanionViewPackagePathRoundTrips },
		{ "ViewUsageCanPrecedeBuiltinLibrary", ViewUsageCanPrecedeBuiltinLibrary },
		{ "ViewDeclarationsRespectVisibility", ViewDeclarationsRespectVisibility },
		{ "ViewRulesSeparateStructureAndBehaviour", ViewRulesSeparateStructureAndBehaviour },
		{ "ViewCreationRejectsConflictingLibrary", ViewCreationRejectsConflictingLibrary },
		{ "ViewRenameAndBuiltinProtection", ViewRenameAndBuiltinProtection },
		{ "UnresolvedRelationshipsProduceDiagnostics", UnresolvedRelationshipsProduceDiagnostics },
		{ "NestedActionRelationshipsUseInnermostScope", NestedActionRelationshipsUseInnermostScope },
		{ "ViewLayoutMigrationAndIsolation", ViewLayoutMigrationAndIsolation },
		{ "ViewLayoutMigratesLegacyParameterIds", ViewLayoutMigratesLegacyParameterIds },
		{ "ViewLayoutMigratesNestedLegacyIdsInBothVersions", ViewLayoutMigratesNestedLegacyIdsInBothVersions },
		{ "ViewLayoutProtectsOnlyRejectedSidecars", ViewLayoutProtectsOnlyRejectedSidecars },
		{ "RecentProjectsKeepFiveAndMoveDuplicatesToFront", RecentProjectsKeepFiveAndMoveDuplicatesToFront },
		{ "ProjectWorkspaceCreatesCompatibleFilesAndMetadata", ProjectWorkspaceCreatesCompatibleFilesAndMetadata },
		{ "CreateNewWorkspaceCreatesAndResolvesLinkedSysMLFiles", CreateNewWorkspaceCreatesAndResolvesLinkedSysMLFiles },
		{ "NewWorkspaceAcceptsEmptyDirectoryAndPreservesNonempty", NewWorkspaceAcceptsEmptyDirectoryAndPreservesNonempty },
		{ "SaveNewDoesNotOverwriteExistingFile", SaveNewDoesNotOverwriteExistingFile },
		{ "ParserReportsUnbalancedBraces", ParserReportsUnbalancedBraces },
		{ "AddPartCreatesDefinitionAndUsage", AddPartCreatesDefinitionAndUsage },
		{ "AddActionFlowCreatesOrderedSteps", AddActionFlowCreatesOrderedSteps },
		{ "CreatedIdentityPersistsAndIsDistinct", CreatedIdentityPersistsAndIsDistinct },
		{ "IdentityDiagnosticsAndOwnership", IdentityDiagnosticsAndOwnership },
		{ "IdentityDefinitionConflictsAreSafe", IdentityDefinitionConflictsAreSafe },
		{ "IdentityMetadataErrorsAndPortDefinitions", IdentityMetadataErrorsAndPortDefinitions },
		{ "OwnedPortsAndInterfaces", OwnedPortsAndInterfaces },
		{ "CreatePortOnTypedUsage", CreatePortOnTypedUsage },
		{ "ConnectInheritedPorts", ConnectInheritedPorts },
		{ "MoveAndInstantiateDefinitions", MoveAndInstantiateDefinitions },
		{ "CreateToolsInSelectedPackageAndInstantiatePort", CreateToolsInSelectedPackageAndInstantiatePort },
		{ "DropCommandsKeepUiIndependent", DropCommandsKeepUiIndependent },
		{ "DropCommandsApplyPortViewPolicy", DropCommandsApplyPortViewPolicy },
		{ "AddActionParameterRequiresAndUsesSelectedAction", AddActionParameterRequiresAndUsesSelectedAction },
		{ "AddParameterKeepsActionSyntaxAndIdentity", AddParameterKeepsActionSyntaxAndIdentity },
		{ "ParserRecognizesFlowMessageAndSuccession", ParserRecognizesFlowMessageAndSuccession },
		{ "SetPropertyEditsNameAndReportsIdChange", SetPropertyEditsNameAndReportsIdChange },
		{ "SetPropertyRejectsInvalidNameAndType", SetPropertyRejectsInvalidNameAndType },
		{ "SaveAndOpenRoundTripUtf8", SaveAndOpenRoundTripUtf8 },
		{ "OpenRejectsInvalidUtf8WithoutChangingModel", OpenRejectsInvalidUtf8WithoutChangingModel },
		{ "SaveRejectsUnwritablePath", SaveRejectsUnwritablePath }
	};

	std::size_t failed{};
	for (auto const& [name, run] : tests)
	{
		try
		{
			run();
			std::cout << "PASS " << name << '\n';
		}
		catch (std::exception const& error)
		{
			++failed;
			std::cerr << "FAIL " << name << ": " << error.what() << '\n';
		}
	}
	std::cout << tests.size() - failed << '/' << tests.size() << " tests passed\n";
	return failed == 0 ? 0 : 1;
}
