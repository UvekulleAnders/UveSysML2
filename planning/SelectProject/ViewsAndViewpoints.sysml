// Companion views for UF-SP-01 - Select project.
// Views are planning projections and contain no modeled nodes or flows until the open design baseline is approved.
package SelectProject {
    package UveViewpoints {
        viewpoint def PartRelationshipsViewpoint;
        view def PartRelationshipsView { viewpoint vp : PartRelationshipsViewpoint; }
        viewpoint def ActivityRelationshipsViewpoint;
        view def ActivityRelationshipsView { viewpoint vp : ActivityRelationshipsViewpoint; }
        viewpoint def StaticStructureViewpoint;
        view def StaticStructureView { viewpoint vp : StaticStructureViewpoint; }
        viewpoint def BehaviourViewpoint;
        view def BehaviourView { viewpoint vp : BehaviourViewpoint; }
    }

    view PlannedSelectProjectActivity : UveViewpoints::ActivityRelationshipsView;
    view PlannedSelectProjectStructure : UveViewpoints::StaticStructureView;
}
