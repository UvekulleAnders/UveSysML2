#include "SysMLModel.h"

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
		source.LoadText(L"package Demo { part def Café; }");
		std::wstring error;
		Require(source.Save(path, error), "Saving valid UTF-8 SysML source should succeed.");
		uve::SysMLModel loaded;
		Require(loaded.Open(path, error), "Opening saved SysML source should succeed.");
		Require(loaded.Source() == source.Source(), "Saved and reopened source should match.");
		FindElement(loaded, uve::ModelElementKind::PartDefinition, L"Caf");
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
	std::vector<Test> const tests{
		{ "NewModelHasRootPackage", NewModelHasRootPackage },
		{ "ParserRecognizesPartsActionsAndOwnedParameters", ParserRecognizesPartsActionsAndOwnedParameters },
		{ "ParserRecognizesNestedPackages", ParserRecognizesNestedPackages },
		{ "PackageCreationAndRename", PackageCreationAndRename },
		{ "ImportsResolveVisibleMembersInOpenFile", ImportsResolveVisibleMembersInOpenFile },
		{ "ImportsRespectPackageVisibilityAndNearestScope", ImportsRespectPackageVisibilityAndNearestScope },
		{ "UnsupportedImportsAndReferencedPackageRenameAreSafe", UnsupportedImportsAndReferencedPackageRenameAreSafe },
		{ "ParserReportsUnbalancedBraces", ParserReportsUnbalancedBraces },
		{ "AddPartCreatesDefinitionAndUsage", AddPartCreatesDefinitionAndUsage },
		{ "AddActionFlowCreatesOrderedSteps", AddActionFlowCreatesOrderedSteps },
		{ "AddActionParameterRequiresAndUsesSelectedAction", AddActionParameterRequiresAndUsesSelectedAction },
		{ "ParserRecognizesFlowMessageAndSuccession", ParserRecognizesFlowMessageAndSuccession },
		{ "SetPropertyEditsNameAndReportsIdChange", SetPropertyEditsNameAndReportsIdChange },
		{ "SetPropertyRejectsInvalidNameAndType", SetPropertyRejectsInvalidNameAndType },
		{ "SaveAndOpenRoundTripUtf8", SaveAndOpenRoundTripUtf8 },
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
