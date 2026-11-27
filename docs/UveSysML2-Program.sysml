package UveSysML2Program {
	part def ModelingApplication {
		part workspace : ModelingWorkspace;
		part model : SysMLModelService;
		part presentation : ModelingPresentation;
		part persistence : ModelPersistence;
	}

	part def ModelingWorkspace {
		part explorer : ModelExplorer;
		part canvas : DiagramCanvas;
		part toolbox : ModelingToolbox;
		part properties : PropertiesInspector;
	}

	part def SysMLModelService {
		in item sourceText : SysMLText;
		out item parsedModel : ParsedModel;
		out item diagnostics : DiagnosticSet;

		action def OpenModel {
			in item filePath : FilePath;
			out item sourceText : SysMLText;
		}

		action def ParseModel {
			in item sourceText : SysMLText;
			out item parsedModel : ParsedModel;
			out item diagnostics : DiagnosticSet;
		}

		action def EditModel {
			in item element : ModelElement;
			in item propertyValue : PropertyValue;
			out item updatedSource : SysMLText;
		}

		action def AddPart {
			in item workspace : ModelingWorkspace;
			out item updatedModel : ParsedModel;
		}

		action def AddAction {
			in item workspace : ModelingWorkspace;
			out item updatedModel : ParsedModel;
		}

		action def AddActionParameter {
			in item action : ActionElement;
			out item parameter : ActionParameter;
		}
	}

	part def ModelPersistence {
		action def LoadUtf8 {
			in item filePath : FilePath;
			out item sourceText : SysMLText;
		}

		action def SaveUtf8 {
			in item filePath : FilePath;
			in item sourceText : SysMLText;
			out item saveResult : SaveResult;
		}

		action def SaveDiagramLayout {
			in item layout : DiagramLayout;
			out item layoutResult : SaveResult;
		}
	}

	part def ModelingPresentation {
		action def RenderExplorer {
			in item model : ParsedModel;
			out item explorerContent : ExplorerContent;
		}

		action def RenderDiagram {
			in item model : ParsedModel;
			in item layout : DiagramLayout;
			out item diagramContent : DiagramContent;
		}

		action def InspectElement {
			in item element : ModelElement;
			out item propertyContent : PropertyContent;
		}
	}

	part def ModelingToolbox {
		item supportsPartDefinitions;
		item supportsPartUsages;
		item supportsActionDefinitions;
		item supportsActionUsages;
		item supportsActionParameters;
		item supportsActionFlows;
	}

	part def ModelElement;
	part def ActionElement;
	part def ActionParameter;
	part def ParsedModel;
	part def SysMLText;
	part def FilePath;
	part def PropertyValue;
	part def DiagnosticSet;
	part def SaveResult;
	part def DiagramLayout;
	part def ExplorerContent;
	part def DiagramContent;
	part def PropertyContent;

	action def EditAndSaveModel {
		action open;
		action parse;
		action render;
		action edit;
		action save;
		first open then parse then render then edit then save;
	}
}
