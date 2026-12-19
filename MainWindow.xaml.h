#pragma once

#include "MainWindow.g.h"
#include "ModelEditCommands.h"
#include "SysMLModel.h"
#include "ViewLayout.h"
#include "RecentProjects.h"
#include "ProjectWorkspace.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>

namespace winrt::UveSysML2::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        void OnNewClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnOpenClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSaveClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSaveAsClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSaveViewClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnPropertiesPanelToggleClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnToolboxPanelToggleClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnDockTargetDragOver(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnDockCenterDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnDockTopDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnDockLeftDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnDockRightDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnDockBottomDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnToolboxTitleDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnPropertiesTitleDrop(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::DragEventArgs const&);
        void OnAboutClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddPackageClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddPartClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddActionFlowClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddPortClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddActionParameterClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAddViewClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnApplyPropertiesClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnCreateViewClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnViewSelectionChanged(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
        void OnExplorerSelectionChanged(winrt::Microsoft::UI::Xaml::Controls::TreeView const&, winrt::Microsoft::UI::Xaml::Controls::TreeViewSelectionChangedEventArgs const&);
        void OnInitialViewNewClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnInitialViewOpenClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

        int32_t MyProperty();
        void MyProperty(int32_t value);

    private:
        void RenderModel();
        void RenderProperties();
        void ShowNewDialog(bool createProjectByDefault);
        void CreateProjectFiles(std::filesystem::path const& path);
        void ShowAddView(std::wstring const& packageId);
        void ShowAddElement(std::wstring const& ownerId);
        void AddElementTo(std::wstring const& ownerId, uve::DropKind kind);
        void ApplyToolDrop(uve::DropKind kind);
        void ConfigureDragSource(winrt::Microsoft::UI::Xaml::UIElement const& source, std::wstring const& kind, std::wstring const& id);
        void ConfigureDropTarget(winrt::Microsoft::UI::Xaml::UIElement const& target, std::wstring const& id, bool canvas);
        void HandleDrop(std::wstring const& targetId, bool canvas, winrt::Windows::Foundation::Point const& point);
        void SelectElement(std::wstring const& elementId);
        void ApplyPropertyEdit(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value);
        bool SaveModel(bool saveAs);
        bool SaveView();
        bool OpenProject(std::filesystem::path const& path);
        bool RememberRecentProject(std::filesystem::path const& path);
        void RefreshProjectSelectionView();
        void RefreshRecentProjectsMenu();
        void OnRecentProjectClicked(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void SetStatus(std::wstring const& text);
        void ConfigureDockPanelDrag(winrt::Microsoft::UI::Xaml::UIElement const& titleBar, std::wstring const& panelName);
        void DockPanel(std::wstring const& panelName, std::wstring const& position);
        void RefreshDockLayout();
        bool IsPanelVisible(std::wstring const& panelName) const;
        void SetPanelVisible(std::wstring const& panelName, bool visible);

        uve::SysMLModel m_model;
        uve::SysMLModel m_viewsModel;
        uve::ViewLayout m_layout;
        uve::RecentProjects m_recentProjects;
        Microsoft::UI::Xaml::FrameworkElement m_draggedElement{ nullptr };
        std::wstring m_dragSourceKind;
        std::wstring m_dragSourceId;
        std::wstring m_draggedElementId;
        std::wstring m_selectedElementId;
        double m_dragPointerStartX{};
        double m_dragPointerStartY{};
        double m_dragElementStartX{};
        double m_dragElementStartY{};
        bool m_isDragging{};
        bool m_isDirty{};
        bool m_isUpdatingUI{};
        bool m_resetExplorerExpansion{};
        bool m_propertiesVisible{ true };
        bool m_toolboxVisible{ true };
        std::wstring m_dockingPanel;
        std::wstring m_propertiesDock{ L"right" };
        std::wstring m_toolboxDock{ L"right" };
    };
}

namespace winrt::UveSysML2::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
