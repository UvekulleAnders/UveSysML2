package requirements {
    package ProjectManagement {
        requirement def ProjectManagementRequirement {
            doc /* A project-specific requirement for project selection and management. */
        }

        requirement <'UR-SP-PM-01'> startupProjectSelection : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* At startup, provide the project-selection view with New, Open existing, recent projects, and a way to select favourites. */
        }

        requirement <'UR-SP-PM-02'> newDirectorySafety : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* New creates a project in a directory that does not exist and can be created, or in an existing empty directory. Reject a nonempty or uncreatable destination clearly; do not overwrite user files, add a recent entry, or show success on failure. */
        }

        requirement <'UR-SP-PM-03'> openExistingProjectOrFile : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* Open existing opens either a project (.uveproject.json) or a .sysml file from an existing, possibly populated directory. */
        }

        requirement <'UR-SP-PM-04'> projectStructureFile : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* Use Option A: the base structure is in ProjectName.sysml, with the existing views companion. Preserve the existing multi-file import, edit, and save capability; this requirement does not remove other resource files. */
        }

        requirement <'UR-SP-PM-05'> recentProjectLimitAndPresentation : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* Show at most five recent projects, each with its name and location. */
        }

        requirement <'UR-SP-PM-06'> recentProjectSuccessRules : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* Add a project to recents only after it has loaded or opened successfully, or a new project has saved successfully. Failed operations must not add recents or show success. */
        }

        requirement <'UR-SP-PM-07'> makeRecentProjectFavourite : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* From a recent project, right-click and choose “Make favourite” to select it as a favourite. */
        }

        requirement <'UR-SP-PM-08'> failureNoOverwriteOrSuccess : ProjectManagementRequirement {
            subject system : structure::UveSysML2Application;
            doc /* Failed New, Open, or save operations must not overwrite existing user files or report success. */
        }
    }
}
