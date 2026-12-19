#include "pch.h"
#include "MainWindow.xaml.h"
#include "ModelEditCommands.h"
#include "UveVersion.h"
#include "ViewpointRules.h"
#include "RecentProjects.h"
#include "ProjectWorkspace.h"
#include <commdlg.h>
#include <shobjidl.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Xaml.Hosting.h>
#include <winrt/Microsoft.UI.Text.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.UI.h>
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cwctype>
#include <functional>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "Comdlg32.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
    void ConfigureExplorerContextMenu(FrameworkElement const& header, uve::ModelElement const& element, std::function<void(std::wstring const&)> const& addView, std::function<void(std::wstring const&)> const& addElement);
    std::wstring KindLabel(uve::ModelElementKind kind)
    {
        switch (kind)
        {
        case uve::ModelElementKind::Package: return L"Package";
        case uve::ModelElementKind::PartDefinition: return L"Part Definition";
        case uve::ModelElementKind::PartUsage: return L"Part Usage";
        case uve::ModelElementKind::ActionDefinition: return L"Action Definition";
        case uve::ModelElementKind::ActionUsage: return L"Action Step";
        case uve::ModelElementKind::ActionParameter: return L"Action Parameter";
        case uve::ModelElementKind::PortDefinition: return L"Port Definition";
        case uve::ModelElementKind::PortUsage: return L"Port Usage";
        case uve::ModelElementKind::InterfaceDefinition: return L"Interface Definition";
        case uve::ModelElementKind::InterfaceUsage: return L"Interface Usage";
        case uve::ModelElementKind::RequirementDefinition: return L"Requirement Definition";
        case uve::ModelElementKind::RequirementUsage: return L"Requirement";
        case uve::ModelElementKind::ViewpointDefinition: return L"Viewpoint Definition";
        case uve::ModelElementKind::ViewDefinition: return L"View Definition";
        case uve::ModelElementKind::ViewUsage: return L"View";
        }
        return L"Element";
    }

    FrameworkElement ExplorerIcon(uve::ModelElementKind kind, TextBlock const& label)
    {
        Grid icon;
        icon.Width(16);
        icon.Height(16);
        icon.VerticalAlignment(VerticalAlignment::Center);
        icon.IsHitTestVisible(false);

        auto bindForeground = [&label](FrameworkElement const& target, DependencyProperty const& property)
        {
            Data::Binding binding;
            binding.Source(label);
            binding.Path(PropertyPath{ L"Foreground" });
            target.SetBinding(property, binding);
        };

        if (kind == uve::ModelElementKind::Package)
        {
            Border tab;
            tab.Width(7);
            tab.Height(4);
            bindForeground(tab, Border::BorderBrushProperty());
            tab.BorderThickness(Thickness{ 1, 1, 1, 0 });
            tab.HorizontalAlignment(HorizontalAlignment::Left);
            tab.VerticalAlignment(VerticalAlignment::Top);
            tab.Margin(Thickness{ 1, 1, 0, 0 });
            icon.Children().Append(tab);
            Border body;
            bindForeground(body, Border::BorderBrushProperty());
            body.BorderThickness(Thickness{ 1, 1, 1, 1 });
            body.Margin(Thickness{ 1, 4, 1, 2 });
            icon.Children().Append(body);
            return icon;
        }

        bool const usage = kind == uve::ModelElementKind::PartUsage ||
            kind == uve::ModelElementKind::ActionUsage || kind == uve::ModelElementKind::ViewUsage ||
            kind == uve::ModelElementKind::ActionParameter || kind == uve::ModelElementKind::PortUsage ||
            kind == uve::ModelElementKind::InterfaceUsage || kind == uve::ModelElementKind::RequirementUsage;
        Border outline;
        outline.Margin(Thickness{ 1, 1, 1, 1 });
        bindForeground(outline, Border::BorderBrushProperty());
        outline.BorderThickness(Thickness{ 1, 1, 1, 1 });
        if (usage) outline.CornerRadius(CornerRadius{ 3, 3, 3, 3 });
        icon.Children().Append(outline);

        TextBlock symbol;
        switch (kind)
        {
        case uve::ModelElementKind::PartDefinition:
        case uve::ModelElementKind::PartUsage: symbol.Text(L"P"); break;
        case uve::ModelElementKind::ActionDefinition:
        case uve::ModelElementKind::ActionUsage: symbol.Text(L"A"); break;
        case uve::ModelElementKind::ActionParameter: symbol.Text(L"I"); break;
        case uve::ModelElementKind::PortDefinition:
        case uve::ModelElementKind::PortUsage: symbol.Text(L"Pt"); break;
        case uve::ModelElementKind::InterfaceDefinition:
        case uve::ModelElementKind::InterfaceUsage: symbol.Text(L"If"); break;
        case uve::ModelElementKind::RequirementDefinition:
        case uve::ModelElementKind::RequirementUsage: symbol.Text(L"R"); break;
        case uve::ModelElementKind::ViewpointDefinition: symbol.Text(L"Vp"); break;
        case uve::ModelElementKind::ViewDefinition:
        case uve::ModelElementKind::ViewUsage: symbol.Text(L"V"); break;
        default: break;
        }
        symbol.FontSize(8);
        bindForeground(symbol, TextBlock::ForegroundProperty());
        symbol.HorizontalAlignment(HorizontalAlignment::Center);
        symbol.VerticalAlignment(VerticalAlignment::Center);
        icon.Children().Append(symbol);
        return icon;
    }

    Grid ExplorerHeader(uve::ModelElement const& element)
    {
        TextBlock label;
        auto labelText = element.name;
        if (element.kind == uve::ModelElementKind::RequirementDefinition || element.kind == uve::ModelElementKind::RequirementUsage)
        {
            auto const identifier = std::find_if(element.properties.begin(), element.properties.end(), [](uve::ModelProperty const& property)
                { return property.key == L"identifier"; });
            if (identifier != element.properties.end()) labelText = identifier->value + L" " + labelText;
        }
        label.Text(hstring{ labelText });
        label.TextWrapping(TextWrapping::Wrap);
        label.Margin(Thickness{ 6, 0, 0, 0 });
        Grid header;
        ColumnDefinition iconColumn;
        iconColumn.Width(GridLength{ 16, GridUnitType::Pixel });
        header.ColumnDefinitions().Append(iconColumn);
        header.ColumnDefinitions().Append(ColumnDefinition{});
        header.Tag(box_value(hstring{ element.id }));
        header.Children().Append(ExplorerIcon(element.kind, label));
        Grid::SetColumn(label, 1);
        header.Children().Append(label);
        return header;
    }

    void ConfigureExplorerContextMenu(FrameworkElement const& header, uve::ModelElement const& element,
        std::function<void(std::wstring const&)> const& addView, std::function<void(std::wstring const&)> const& addElement)
    {
        MenuFlyout menu;
        MenuFlyoutItem viewItem;
        viewItem.Text(L"Add View");
        viewItem.IsEnabled(element.kind == uve::ModelElementKind::Package);
        auto const id = element.id;
        viewItem.Click([addView, id](winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&) { addView(id); });
        MenuFlyoutItem elementItem;
        elementItem.Text(L"Add Element");
        elementItem.Click([addElement, id](winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&) { addElement(id); });
        menu.Items().Append(viewItem);
        menu.Items().Append(elementItem);
        header.ContextFlyout(menu);
    }

    winrt::Windows::UI::Color ElementColor(uve::ModelElementKind kind)
    {
        switch (kind)
        {
        case uve::ModelElementKind::Package: return { 255, 226, 232, 240 };
        case uve::ModelElementKind::PartDefinition: return { 255, 216, 235, 248 };
        case uve::ModelElementKind::PartUsage: return { 255, 224, 242, 232 };
        case uve::ModelElementKind::ActionDefinition: return { 255, 255, 238, 204 };
        case uve::ModelElementKind::ActionUsage: return { 255, 255, 248, 225 };
        }
        return { 255, 240, 240, 240 };
    }

    bool ChooseOpenPath(std::filesystem::path& path, std::wstring& error)
    {
        std::array<wchar_t, 32768> fileName{};
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.lpstrFilter = L"Project files (*.uveproject.json;*.sysml)\0*.uveproject.json;*.sysml\0SysML files (*.sysml)\0*.sysml\0All files (*.*)\0*.*\0\0";
        dialog.lpstrFile = fileName.data();
        dialog.nMaxFile = static_cast<DWORD>(fileName.size());
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&dialog))
        {
            auto const dialogError = CommDlgExtendedError();
            if (dialogError) error = L"Could not open the project file picker (error " + std::to_wstring(dialogError) + L").";
            return false;
        }
        path = std::filesystem::path(fileName.data());
        return true;
    }

    bool ChooseProjectDirectory(std::filesystem::path& path, std::wstring& error)
    {
        winrt::com_ptr<IFileOpenDialog> dialog;
        auto result = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(dialog.put()));
        if (FAILED(result))
        {
            error = L"Could not create the project folder picker (error " + std::to_wstring(static_cast<unsigned long>(result)) + L").";
            return false;
        }
        FILEOPENDIALOGOPTIONS options{};
        result = dialog->GetOptions(&options);
        if (SUCCEEDED(result)) result = dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_PATHMUSTEXIST);
        if (FAILED(result))
        {
            error = L"Could not configure the project folder picker (error " + std::to_wstring(static_cast<unsigned long>(result)) + L").";
            return false;
        }
        result = dialog->Show(nullptr);
        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return false;
        if (FAILED(result))
        {
            error = L"Could not display the project folder picker (error " + std::to_wstring(static_cast<unsigned long>(result)) + L").";
            return false;
        }
        winrt::com_ptr<IShellItem> item;
        result = dialog->GetResult(item.put());
        if (FAILED(result))
        {
            error = L"Could not read the selected project folder (error " + std::to_wstring(static_cast<unsigned long>(result)) + L").";
            return false;
        }
        PWSTR folder{};
        result = item->GetDisplayName(SIGDN_FILESYSPATH, &folder);
        if (FAILED(result))
        {
            error = L"Could not read the selected project folder path (error " + std::to_wstring(static_cast<unsigned long>(result)) + L").";
            return false;
        }
        path = folder;
        CoTaskMemFree(folder);
        return true;
    }

    bool ChooseSavePath(std::filesystem::path const& currentPath, std::filesystem::path& path)
    {
        std::array<wchar_t, 32768> fileName{};
        auto const suggestedName = currentPath.empty() ? std::wstring(L"UveSysML2.sysml") : currentPath.filename().wstring();
        std::copy_n(suggestedName.begin(), (std::min)(suggestedName.size(), fileName.size() - 1), fileName.begin());
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.lpstrFilter = L"SysML files (*.sysml)\0*.sysml\0All files (*.*)\0*.*\0\0";
        dialog.lpstrFile = fileName.data();
        dialog.nMaxFile = static_cast<DWORD>(fileName.size());
        dialog.lpstrDefExt = L"sysml";
        dialog.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameW(&dialog)) return false;
        path = std::filesystem::path(fileName.data());
        return true;
    }

    std::filesystem::path ViewsAndViewpointsPath(std::filesystem::path const& modelPath)
    {
        return modelPath.parent_path() / L"ViewsAndViewpoints.sysml";
    }
}

namespace winrt::UveSysML2::implementation
{
    MainWindow::MainWindow()
    {
        InitializeComponent();
        auto tool = [this](FrameworkElement const& item, std::wstring const& labelText, std::wstring const& kind, uve::ModelElementKind iconKind)
        {
            TextBlock label;
            label.Text(hstring{ labelText });
            label.Margin(Thickness{ 8, 0, 0, 0 });
            StackPanel content;
            content.Orientation(Orientation::Horizontal);
            content.Children().Append(ExplorerIcon(iconKind, label));
            content.Children().Append(label);
            item.as<Border>().Child(content);
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(item, hstring{ labelText });
            ConfigureDragSource(item, kind, L"");
        };
        tool(AddPackageTool(), L"Package", L"package", uve::ModelElementKind::Package);
        tool(AddPartTool(), L"Part (definition and usage)", L"part", uve::ModelElementKind::PartDefinition);
        tool(AddPortTool(), L"Port", L"port-tool", uve::ModelElementKind::PortUsage);
        tool(AddActionFlowTool(), L"Action flow", L"action", uve::ModelElementKind::ActionDefinition);
        tool(AddActionParameterTool(), L"Input parameter", L"parameter", uve::ModelElementKind::ActionParameter);
        ConfigureDropTarget(DiagramCanvas(), L"", true);
        for (auto const& rule : uve::BuiltinViewpoints()) ViewpointSelector().Items().Append(box_value(hstring{ rule.name }));
        ViewpointSelector().SelectedIndex(0);
        m_model.NewModel();
        m_viewsModel.NewModel();
        std::wstring recentError;
        if (!m_recentProjects.Load(uve::RecentProjects::DefaultPath(), recentError))
            SetStatus(L"Recent projects could not be loaded: " + recentError);
        RefreshProjectSelectionView();
        RefreshRecentProjectsMenu();
        ConfigureDockPanelDrag(ToolboxTitleBar(), L"toolbox");
        ConfigureDockPanelDrag(PropertiesTitleBar(), L"properties");
        uint32_t panelIndex{};
        if (DockRoot().Children().IndexOf(ToolboxPanel(), panelIndex)) DockRoot().Children().RemoveAt(panelIndex);
        if (DockRoot().Children().IndexOf(PropertiesPanel(), panelIndex)) DockRoot().Children().RemoveAt(panelIndex);
        RefreshDockLayout();
        RenderModel();
    }

    void MainWindow::RefreshProjectSelectionView()
    {
        RecentProjectsList().Children().Clear();
        for (auto const& project : m_recentProjects.Items())
        {
            StackPanel row;
            row.Spacing(2);
            TextBlock name;
            name.Text(project.name);
            name.FontWeight(Microsoft::UI::Text::FontWeights::SemiBold());
            TextBlock location;
            location.Text(project.location.wstring());
            location.Foreground(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(winrt::Windows::UI::ColorHelper::FromArgb(255, 102, 102, 102)));
            location.TextWrapping(TextWrapping::Wrap);
            Button open;
            open.Content(box_value(L"Open"));
            open.Tag(box_value(project.location.wstring()));
            open.Click({ this, &MainWindow::OnRecentProjectClicked });
            row.Children().Append(name);
            row.Children().Append(location);
            row.Children().Append(open);
            RecentProjectsList().Children().Append(row);
        }
        NoRecentProjectsText().Visibility(m_recentProjects.Items().empty() ? Visibility::Visible : Visibility::Collapsed);
        ProjectSelectionView().Visibility(m_model.Path().empty() ? Visibility::Visible : Visibility::Collapsed);
    }

    void MainWindow::RefreshRecentProjectsMenu()
    {
        RecentProjectsMenu().Items().Clear();
        for (auto const& project : m_recentProjects.Items())
        {
            MenuFlyoutItem item;
            item.Text(project.name + L" — " + project.location.wstring());
            item.Tag(box_value(project.location.wstring()));
            item.Click({ this, &MainWindow::OnRecentProjectClicked });
            RecentProjectsMenu().Items().Append(item);
        }
        RecentProjectsMenu().IsEnabled(!m_recentProjects.Items().empty());
    }

    bool MainWindow::RememberRecentProject(std::filesystem::path const& path)
    {
        auto updatedProjects = m_recentProjects;
        updatedProjects.Add(path.stem().wstring(), path);
        std::wstring error;
        if (!updatedProjects.Save(uve::RecentProjects::DefaultPath(), error))
        {
            SetStatus(L"Project saved, but it could not be added to the recent-project list: " + error);
            return false;
        }
        m_recentProjects = std::move(updatedProjects);
        RefreshProjectSelectionView();
        RefreshRecentProjectsMenu();
        return true;
    }

    void MainWindow::OnInitialViewNewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ShowNewDialog(true);
    }

    void MainWindow::OnInitialViewOpenClicked(IInspectable const&, RoutedEventArgs const&)
    {
        OnOpenClicked(IInspectable{ nullptr }, RoutedEventArgs{});
    }

    void MainWindow::OnRecentProjectClicked(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto control = sender.as<FrameworkElement>();
        if (!control.Tag()) return;
        auto const location = std::wstring(unbox_value<hstring>(control.Tag()).c_str());
        OpenProject(std::filesystem::path(location));
    }

    void MainWindow::ConfigureDragSource(UIElement const& source, std::wstring const& kind, std::wstring const& id)
    {
        source.CanDrag(true);
        source.DragStarting([this, kind, id](UIElement const&, DragStartingEventArgs const& args)
        {
            m_dragSourceKind = kind;
            m_dragSourceId = id;
            args.Data().SetText(L"UveSysML2 element");
            args.AllowedOperations(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Copy);
            SetStatus(L"Drag onto an owner or view.");
        });
        source.DropCompleted([this](UIElement const&, DropCompletedEventArgs const&)
        {
            m_dragSourceKind.clear();
            m_dragSourceId.clear();
        });
    }

    void MainWindow::ConfigureDropTarget(UIElement const& target, std::wstring const& id, bool canvas)
    {
        target.AllowDrop(true);
        target.DragOver([this](IInspectable const&, DragEventArgs const& args)
        {
            if (m_dragSourceKind.empty()) return;
            args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Copy);
            args.Handled(true);
        });
        target.Drop([this, id, canvas](IInspectable const&, DragEventArgs const& args)
        {
            if (m_dragSourceKind.empty()) return;
            auto const point = args.GetPosition(DiagramCanvas());
            args.Handled(true);
            HandleDrop(id, canvas, point);
        });
    }

    void MainWindow::HandleDrop(std::wstring const& targetId, bool canvas, Windows::Foundation::Point const& point)
    {
        auto const kind = m_dragSourceKind;
        auto const sourceId = m_dragSourceId;
        m_dragSourceKind.clear();
        m_dragSourceId.clear();
        auto destination = targetId;
        if (canvas)
        {
            auto const children = DiagramCanvas().Children();
            for (auto index = children.Size(); index > 0; --index)
            {
                auto const card = children.GetAt(index - 1).try_as<Border>();
                if (!card || !card.Tag()) continue;
                auto const left = Canvas::GetLeft(card);
                auto const top = Canvas::GetTop(card);
                if (point.X >= left && point.X <= left + card.ActualWidth() && point.Y >= top && point.Y <= top + card.ActualHeight())
                {
                    destination = unbox_value<hstring>(card.Tag()).c_str();
                    break;
                }
            }
        }
        auto const active = std::find_if(m_viewsModel.Views().begin(), m_viewsModel.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); });
        std::optional<uve::DropKind> dropKind;
        if (kind == L"tree") dropKind = uve::DropKind::Tree;
        else if (kind == L"port-link") dropKind = uve::DropKind::PortLink;
        else if (kind == L"package") dropKind = uve::DropKind::Package;
        else if (kind == L"part") dropKind = uve::DropKind::Part;
        else if (kind == L"port-tool") dropKind = uve::DropKind::Port;
        else if (kind == L"action") dropKind = uve::DropKind::Action;
        else if (kind == L"parameter") dropKind = uve::DropKind::Parameter;
        if (!dropKind)
        {
            SetStatus(L"Unknown drag source.");
            return;
        }
        std::optional<uve::ViewpointKind> viewpoint;
        if (active != m_viewsModel.Views().end()) viewpoint = active->viewpoint;
        auto const result = uve::ApplyDrop(m_model, { *dropKind, sourceId, destination, canvas, viewpoint });
        if (!result.success)
        {
            SetStatus(result.error);
            return;
        }
        m_layout.RemapElementIds(result.idChanges);
        for (auto const& [oldId, newId] : result.idChanges)
            if (m_selectedElementId == oldId) m_selectedElementId = newId;
        if (!result.createdId.empty()) m_layout.SetPosition(result.createdId, { point.X, point.Y });
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Model updated. Save the model to persist the change.");
    }

    void MainWindow::OnNewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ShowNewDialog(false);
    }

    void MainWindow::ShowNewDialog(bool createProjectByDefault)
    {
        ContentDialog dialog;
        dialog.XamlRoot(Content().as<FrameworkElement>().XamlRoot());
        dialog.Title(box_value(L"Create new"));
        dialog.PrimaryButtonText(L"Create");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        RadioButton newFile;
        newFile.Content(box_value(L"SysML file — create a blank model and choose its path when saving."));
        newFile.IsChecked(!createProjectByDefault);
        RadioButton newProject;
        newProject.Content(box_value(L"Model project — choose a project folder and main SysML filename."));
        newProject.IsChecked(createProjectByDefault);
        StackPanel choices;
        choices.Spacing(12.0);
        choices.Children().Append(newFile);
        choices.Children().Append(newProject);
        dialog.Content(choices);

        auto operation = dialog.ShowAsync();
        operation.Completed([this, newProject](auto const& completed, auto const&)
        {
            if (completed.GetResults() != ContentDialogResult::Primary) return;
            auto const createProject = newProject.IsChecked().Value();
            std::filesystem::path projectDirectory;
            if (createProject)
            {
                std::wstring error;
                if (!ChooseProjectDirectory(projectDirectory, error))
                {
                    if (!error.empty()) SetStatus(error);
                    return;
                }
            }
            if (createProject)
            {
                ContentDialog fileNameDialog;
                fileNameDialog.XamlRoot(Content().as<FrameworkElement>().XamlRoot());
                fileNameDialog.Title(box_value(L"Main SysML filename"));
                fileNameDialog.PrimaryButtonText(L"Create");
                fileNameDialog.CloseButtonText(L"Cancel");
                fileNameDialog.DefaultButton(ContentDialogButton::Primary);
                TextBox fileNameInput;
                fileNameInput.Text(L"Model.sysml");
                TextBlock fileNameLabel;
                fileNameLabel.Text(L"Main SysML filename (a project folder with this name will be created)");
                StackPanel fileNameContent;
                fileNameContent.Spacing(8.0);
                fileNameContent.Children().Append(fileNameLabel);
                fileNameContent.Children().Append(fileNameInput);
                fileNameDialog.Content(fileNameContent);
                auto nameOperation = fileNameDialog.ShowAsync();
                nameOperation.Completed([this, fileNameInput, projectDirectory](auto const& nameCompleted, auto const&)
                {
                    if (nameCompleted.GetResults() != ContentDialogResult::Primary) return;
                    auto const enteredName = std::wstring(fileNameInput.Text().c_str());
                    auto fileName = std::filesystem::path(enteredName).filename();
                    if (fileName.empty() || enteredName != fileName.wstring() || fileName == L"." || fileName == L"..")
                    {
                        SetStatus(L"Enter a main SysML filename.");
                        return;
                    }
                    if (fileName.extension().empty()) fileName.replace_extension(L".sysml");
                    else
                    {
                        auto extension = fileName.extension().wstring();
                        std::transform(extension.begin(), extension.end(), extension.begin(), towlower);
                        if (extension != L".sysml")
                        {
                            SetStatus(L"The main model filename must use the .sysml extension.");
                            return;
                        }
                        fileName.replace_extension(L".sysml");
                    }
                    auto const createdDirectory = projectDirectory / fileName.stem();
                    CreateProjectFiles(createdDirectory / fileName);
                });
                return;
            }
            CreateProjectFiles({});
        });
    }

    void MainWindow::CreateProjectFiles(std::filesystem::path const& path)
    {
        auto const createProject = !path.empty();
        if (!createProject)
        {
            m_model.NewModel();
            m_viewsModel.NewModel();
            m_layout.Clear();
            m_selectedElementId.clear();
            m_isDirty = false;
            m_resetExplorerExpansion = true;
            RenderModel();
            SetStatus(L"New SysML model created. Choose Save As to set its file path and name.");
            return;
        }

        std::wstring error;
        std::filesystem::path createdMainPath;
        if (!uve::CreateNewProjectWorkspace(path.parent_path(), path.stem().wstring(), createdMainPath, error))
        {
            SetStatus(error);
            return;
        }
        if (createdMainPath != path)
        {
            SetStatus(L"New project files were created at an unexpected path: " + createdMainPath.wstring());
            return;
        }
        uve::SysMLModel loadedModel;
        if (!loadedModel.Open(path, error))
        {
            SetStatus(L"Project files were created, but the project model could not be loaded: " + error);
            return;
        }
        uve::SysMLModel loadedViewsModel;
        if (!loadedViewsModel.Open(ViewsAndViewpointsPath(path), error))
        {
            SetStatus(L"Project files were created, but the views file could not be loaded: " + error);
            return;
        }
        uve::ViewLayout loadedLayout;
        if (!loadedLayout.Load(path, error))
        {
            SetStatus(L"Project files were created, but the view layout could not be loaded: " + error);
            return;
        }
        m_model = std::move(loadedModel);
        m_viewsModel = std::move(loadedViewsModel);
        m_layout = std::move(loadedLayout);
        m_resetExplorerExpansion = true;
        m_selectedElementId.clear();
        m_isDirty = false;
        bool const recentSaved = RememberRecentProject(path);
        RenderModel();
        if (recentSaved) SetStatus(L"New model project created at " + path.wstring());
    }

    void MainWindow::OnAddPackageClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ApplyToolDrop(uve::DropKind::Package);
    }

    void MainWindow::OnAddPartClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ApplyToolDrop(uve::DropKind::Part);
    }

    void MainWindow::OnAddActionFlowClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ApplyToolDrop(uve::DropKind::Action);
    }

    void MainWindow::OnAddPortClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ApplyToolDrop(uve::DropKind::Port);
    }

    void MainWindow::OnAddActionParameterClicked(IInspectable const&, RoutedEventArgs const&)
    {
        ApplyToolDrop(uve::DropKind::Parameter);
    }

    void MainWindow::ShowAddElement(std::wstring const& ownerId)
    {
        auto const owner = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&ownerId](uve::ModelElement const& element)
            { return element.id == ownerId; });
        if (owner == m_model.Elements().end())
        {
            SetStatus(L"The selected model element no longer exists.");
            return;
        }
        ContentDialog dialog;
        dialog.XamlRoot(Content().as<FrameworkElement>().XamlRoot());
        dialog.Title(box_value(L"Add Element to " + owner->qualifiedName));
        dialog.PrimaryButtonText(L"Add");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);
        ComboBox kindPicker;
        kindPicker.Items().Append(box_value(L"Package"));
        kindPicker.Items().Append(box_value(L"Part"));
        kindPicker.Items().Append(box_value(L"Action flow"));
        kindPicker.Items().Append(box_value(L"Port"));
        kindPicker.Items().Append(box_value(L"Action parameter"));
        kindPicker.SelectedIndex(0);
        dialog.Content(kindPicker);
        auto operation = dialog.ShowAsync();
        operation.Completed([this, ownerId, kindPicker](auto const& completed, auto const&)
        {
            if (completed.GetResults() != ContentDialogResult::Primary) return;
            static constexpr uve::DropKind kinds[] = { uve::DropKind::Package, uve::DropKind::Part,
                uve::DropKind::Action, uve::DropKind::Port, uve::DropKind::Parameter };
            auto const selected = kindPicker.SelectedIndex();
            if (selected < 0 || static_cast<std::size_t>(selected) >= std::size(kinds)) return;
            AddElementTo(ownerId, kinds[selected]);
        });
    }

    void MainWindow::AddElementTo(std::wstring const& ownerId, uve::DropKind kind)
    {
        std::optional<uve::ViewpointKind> viewpoint;
        auto const active = std::find_if(m_viewsModel.Views().begin(), m_viewsModel.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); });
        if (active != m_viewsModel.Views().end()) viewpoint = active->viewpoint;
        auto const result = uve::ApplyDrop(m_model, { kind, L"", ownerId, false, viewpoint });
        if (!result.success)
        {
            SetStatus(result.error);
            return;
        }
        m_layout.RemapElementIds(result.idChanges);
        if (!result.createdId.empty()) m_selectedElementId = result.createdId;
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Element added. Save the project to persist the change.");
    }

    void MainWindow::OnAddViewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        auto const package = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [this](uve::ModelElement const& element)
            { return element.id == m_selectedElementId && element.kind == uve::ModelElementKind::Package; });
        if (package == m_model.Elements().end())
        {
            SetStatus(L"Select a package in the Model Explorer before adding a view.");
            return;
        }
        ShowAddView(package->id);
    }

    void MainWindow::ShowAddView(std::wstring const& packageId)
    {
        auto const package = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&packageId](uve::ModelElement const& element)
            { return element.id == packageId && element.kind == uve::ModelElementKind::Package; });
        if (package == m_model.Elements().end())
        {
            SetStatus(L"Select a package in the Model Explorer before adding a view.");
            return;
        }

        ContentDialog dialog;
        dialog.XamlRoot(Content().as<FrameworkElement>().XamlRoot());
        dialog.Title(box_value(L"Add view to " + package->qualifiedName));
        dialog.PrimaryButtonText(L"Create");
        dialog.CloseButtonText(L"Cancel");
        dialog.DefaultButton(ContentDialogButton::Primary);

        StackPanel content;
        content.Spacing(8.0);
        TextBlock nameLabel;
        nameLabel.Text(L"View name");
        TextBox nameInput;
        nameInput.Text(L"View_1");
        nameInput.SelectAll();
        TextBlock viewpointLabel;
        viewpointLabel.Text(L"Viewpoint");
        ComboBox viewpointInput;
        auto const& definitions = uve::BuiltinViewpoints();
        for (auto const& definition : definitions)
            viewpointInput.Items().Append(box_value(hstring{ definition.name }));
        viewpointInput.SelectedIndex(0);
        content.Children().Append(nameLabel);
        content.Children().Append(nameInput);
        content.Children().Append(viewpointLabel);
        content.Children().Append(viewpointInput);
        dialog.Content(content);

        auto operation = dialog.ShowAsync();
        operation.Completed([this, packageId, nameInput, viewpointInput](auto const& completed, auto const&)
        {
            if (completed.GetResults() != ContentDialogResult::Primary) return;
            auto const selectedIndex = viewpointInput.SelectedIndex();
            auto const& available = uve::BuiltinViewpoints();
            if (selectedIndex < 0 || static_cast<std::size_t>(selectedIndex) >= available.size())
            {
                SetStatus(L"Select a viewpoint before creating the view.");
                return;
            }
            auto const selectedPackage = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [packageId](uve::ModelElement const& element)
                { return element.id == packageId; });
            if (selectedPackage == m_model.Elements().end())
            {
                SetStatus(L"The selected package no longer exists.");
                return;
            }
            std::wstring companionPackageId, viewId, error;
            if (!m_viewsModel.EnsurePackagePath(selectedPackage->qualifiedName, companionPackageId, error))
            {
                SetStatus(error);
                return;
            }
            auto const viewName = std::wstring(nameInput.Text().c_str());
            if (!m_viewsModel.AddView(companionPackageId, viewName, available[static_cast<std::size_t>(selectedIndex)].kind, viewId, error))
            {
                SetStatus(error);
                return;
            }
            m_layout.SetActiveView(viewId);
            m_isDirty = true;
            RenderModel();
            SetStatus(L"View " + viewName + L" created in the selected package. Save the project to persist it.");
        });
    }

    void MainWindow::ApplyToolDrop(uve::DropKind kind)
    {
        std::wstring destination;
        auto const selected = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [this](uve::ModelElement const& element)
            { return element.id == m_selectedElementId; });
        if (selected != m_model.Elements().end()) destination = selected->id;
        auto const active = std::find_if(m_viewsModel.Views().begin(), m_viewsModel.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); });
        std::optional<uve::ViewpointKind> viewpoint;
        if (active != m_viewsModel.Views().end()) viewpoint = active->viewpoint;
        auto const result = uve::ApplyDrop(m_model, { kind, L"", destination, false, viewpoint });
        if (!result.success)
        {
            SetStatus(result.error);
            return;
        }
        m_layout.RemapElementIds(result.idChanges);
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Model updated. Save the model to persist the change.");
    }

    void MainWindow::OnAboutClicked(IInspectable const&, RoutedEventArgs const&)
    {
        std::wstring const packageVersion = UVE_PACKAGE_VERSION;
        auto const first = packageVersion.find(L'.');
        auto const second = packageVersion.find(L'.', first + 1);
        ContentDialog dialog;
        dialog.XamlRoot(Content().as<FrameworkElement>().XamlRoot());
        dialog.Title(box_value(L"About UveSysML2"));
        dialog.Content(box_value(hstring{ L"Version " + packageVersion.substr(0, second) +
            L"\nBuild " UVE_BUILD_NUMBER +
            L"\nBuild date " UVE_BUILD_DATE }));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }

    void MainWindow::OnOpenClicked(IInspectable const&, RoutedEventArgs const&)
    {
        std::filesystem::path path;
        std::wstring error;
        if (!ChooseOpenPath(path, error))
        {
            if (!error.empty()) SetStatus(error);
            return;
        }
        OpenProject(path);
    }

    bool MainWindow::OpenProject(std::filesystem::path const& selectedPath)
    {
        auto path = selectedPath;
        if (path.filename() == L".uveproject.json")
        {
            uve::ProjectWorkspaceMetadata metadata;
            std::wstring metadataError;
            if (!metadata.Load(path.parent_path(), metadataError))
            {
                SetStatus(metadataError);
                return false;
            }
            path = metadata.MainModelPath(path.parent_path());
        }
        uve::SysMLModel loadedModel;
        std::wstring error;
        if (!loadedModel.Open(path, error))
        {
            SetStatus(error);
            return false;
        }
        uve::SysMLModel loadedViewsModel;
        loadedViewsModel.NewModel();
        auto const companionPath = ViewsAndViewpointsPath(path);
        bool const companionExists = std::filesystem::exists(companionPath);
        if (companionExists && !loadedViewsModel.Open(companionPath, error))
        {
            SetStatus(L"Could not open the project views companion: " + error);
            return false;
        }
        if (!companionExists)
        {
            std::wstring companionRootId;
            auto const rootPackage = std::find_if(loadedModel.Elements().begin(), loadedModel.Elements().end(), [](uve::ModelElement const& element)
                { return element.kind == uve::ModelElementKind::Package && element.parentId.empty(); });
            if (rootPackage != loadedModel.Elements().end() &&
                !loadedViewsModel.EnsurePackagePath(rootPackage->qualifiedName, companionRootId, error))
            {
                SetStatus(L"Could not initialize the project views companion: " + error);
                return false;
            }
            if (!loadedViewsModel.Save(companionPath, error))
            {
                SetStatus(L"Could not create the project views companion: " + error);
                return false;
            }
        }
        m_model = std::move(loadedModel);
        m_viewsModel = std::move(loadedViewsModel);
        m_resetExplorerExpansion = true;
        m_layout.Clear();
        m_selectedElementId.clear();
        auto const& elements = m_model.Elements();
        std::vector<std::pair<std::wstring, std::wstring>> legacyCandidates;
        for (auto const& element : elements)
        {
            auto parent = std::find_if(elements.begin(), elements.end(), [&element](uve::ModelElement const& candidate)
                { return candidate.id == element.parentId; });
            if (element.kind == uve::ModelElementKind::ActionParameter)
            {
                auto owner = parent;
                while (owner != elements.end() && owner->kind != uve::ModelElementKind::ActionDefinition)
                    owner = std::find_if(elements.begin(), elements.end(), [&owner](uve::ModelElement const& candidate)
                        { return candidate.id == owner->parentId; });
                if (owner == elements.end()) owner = parent;
                if (owner != elements.end())
                    legacyCandidates.emplace_back(L"action-parameter:" + owner->name + L"." + element.name, element.id);
                continue;
            }

            if (element.kind != uve::ModelElementKind::ActionUsage &&
                element.kind != uve::ModelElementKind::PartUsage &&
                element.kind != uve::ModelElementKind::PartDefinition) continue;
            bool nestedInActionUsage = false;
            auto owner = parent;
            while (owner != elements.end())
            {
                if (owner->kind == uve::ModelElementKind::ActionUsage) nestedInActionUsage = true;
                if (owner->kind == uve::ModelElementKind::ActionDefinition) break;
                owner = std::find_if(elements.begin(), elements.end(), [&owner](uve::ModelElement const& candidate)
                    { return candidate.id == owner->parentId; });
            }
            if (!nestedInActionUsage || owner == elements.end()) continue;

            std::wstring kind;
            switch (element.kind)
            {
            case uve::ModelElementKind::ActionUsage: kind = L"action"; break;
            case uve::ModelElementKind::PartUsage: kind = L"part"; break;
            case uve::ModelElementKind::PartDefinition: kind = L"part-definition"; break;
            default: continue;
            }
            legacyCandidates.emplace_back(kind + L":" + owner->qualifiedName + L"." + element.name, element.id);
        }
        std::vector<std::pair<std::wstring, std::wstring>> legacyElementIds;
        for (auto const& candidate : legacyCandidates)
        {
            if (std::count_if(legacyCandidates.begin(), legacyCandidates.end(), [&candidate](auto const& other)
                { return other.first == candidate.first; }) == 1 && candidate.first != candidate.second)
                legacyElementIds.push_back(candidate);
        }
        if (!m_layout.Load(path, error, legacyElementIds))
        {
            SetStatus(L"Model opened; view layout could not be loaded: " + error);
        }
        else
        {
            auto message = L"Opened " + path.filename().wstring();
            if (!m_model.Diagnostics().empty()) message += L". " + m_model.Diagnostics().front();
            if (!m_viewsModel.Diagnostics().empty()) message += L". " + m_viewsModel.Diagnostics().front();
            SetStatus(message);
        }
        m_isDirty = false;
        if (!m_layout.ActiveView().empty() && std::none_of(m_viewsModel.Views().begin(), m_viewsModel.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); }))
        {
            m_layout.SetActiveView(L"");
            SetStatus(L"The saved active view is not present in this model; no view is selected.");
        }
        RenderModel();
        RefreshProjectSelectionView();
        return true;
    }

    void MainWindow::OnSaveClicked(IInspectable const&, RoutedEventArgs const&)
    {
        SaveModel(false);
    }

    void MainWindow::OnSaveAsClicked(IInspectable const&, RoutedEventArgs const&)
    {
        SaveModel(true);
    }

    void MainWindow::OnSaveViewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        SaveView();
    }

    bool MainWindow::IsPanelVisible(std::wstring const& panelName) const
    {
        return panelName == L"properties" ? m_propertiesVisible : m_toolboxVisible;
    }

    void MainWindow::ConfigureDockPanelDrag(UIElement const& titleBar, std::wstring const& panelName)
    {
        titleBar.CanDrag(true);
        titleBar.DragStarting([this, panelName](UIElement const&, DragStartingEventArgs const& args)
        {
            m_dockingPanel = panelName;
            DockTargets().Visibility(Visibility::Visible);
            DockTargets().IsHitTestVisible(true);
            args.Data().SetText(L"UveSysML2 dock panel");
            args.AllowedOperations(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
        });
        titleBar.DropCompleted([this](UIElement const&, DropCompletedEventArgs const&)
        {
            DockTargets().Visibility(Visibility::Collapsed);
            DockTargets().IsHitTestVisible(false);
            m_dockingPanel.clear();
        });
    }

    void MainWindow::SetPanelVisible(std::wstring const& panelName, bool visible)
    {
        if (panelName == L"properties") m_propertiesVisible = visible;
        else m_toolboxVisible = visible;
        RefreshDockLayout();
    }

    void MainWindow::RefreshDockLayout()
    {
        DockLeftHost().Children().Clear();
        DockRightHost().Children().Clear();
        DockTopHost().Children().Clear();
        DockBottomHost().Children().Clear();
        auto addPanel = [this](std::wstring const& panelName, FrameworkElement const& panel, std::wstring const& position)
        {
            if (!IsPanelVisible(panelName))
            {
                panel.Visibility(Visibility::Collapsed);
                return;
            }
            panel.Visibility(Visibility::Visible);
            panel.Width(position == L"left" || position == L"right" ? 280.0 : NAN);
            panel.Height(position == L"top" || position == L"bottom" ? 180.0 : NAN);
            if (position == L"left") DockLeftHost().Children().Append(panel);
            else if (position == L"top") DockTopHost().Children().Append(panel);
            else if (position == L"bottom") DockBottomHost().Children().Append(panel);
            else DockRightHost().Children().Append(panel);
        };
        addPanel(L"toolbox", ToolboxPanel(), m_toolboxDock);
        addPanel(L"properties", PropertiesPanel(), m_propertiesDock);
        DockLeftColumn().Width(DockLeftHost().Children().Size() ? GridLength{ 280, GridUnitType::Pixel } : GridLength{ 0, GridUnitType::Pixel });
        DockRightColumn().Width(DockRightHost().Children().Size() ? GridLength{ 280, GridUnitType::Pixel } : GridLength{ 0, GridUnitType::Pixel });
        DockTopRow().Height(DockTopHost().Children().Size() ? GridLength{ 180, GridUnitType::Pixel } : GridLength{ 0, GridUnitType::Pixel });
        DockBottomRow().Height(DockBottomHost().Children().Size() ? GridLength{ 180, GridUnitType::Pixel } : GridLength{ 0, GridUnitType::Pixel });
    }

    void MainWindow::OnPropertiesPanelToggleClicked(IInspectable const&, RoutedEventArgs const&)
    {
        SetPanelVisible(L"properties", !m_propertiesVisible);
    }

    void MainWindow::OnToolboxPanelToggleClicked(IInspectable const&, RoutedEventArgs const&)
    {
        SetPanelVisible(L"toolbox", !m_toolboxVisible);
    }

    void MainWindow::OnDockTargetDragOver(IInspectable const&, DragEventArgs const& args)
    {
        if (m_dockingPanel.empty()) return;
        args.AcceptedOperation(Windows::ApplicationModel::DataTransfer::DataPackageOperation::Move);
        args.Handled(true);
    }

    void MainWindow::DockPanel(std::wstring const& panelName, std::wstring const& position)
    {
        if (panelName == L"properties") m_propertiesDock = position;
        else if (panelName == L"toolbox") m_toolboxDock = position;
        RefreshDockLayout();
        DockTargets().Visibility(Visibility::Collapsed);
        DockTargets().IsHitTestVisible(false);
        m_dockingPanel.clear();
    }

    void MainWindow::OnDockCenterDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"right"); }
    void MainWindow::OnDockTopDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"top"); }
    void MainWindow::OnDockLeftDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"left"); }
    void MainWindow::OnDockRightDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"right"); }
    void MainWindow::OnDockBottomDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"bottom"); }
    void MainWindow::OnToolboxTitleDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"right"); }
    void MainWindow::OnPropertiesTitleDrop(IInspectable const&, DragEventArgs const&) { DockPanel(m_dockingPanel, L"right"); }

    void MainWindow::OnCreateViewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        auto packageId = m_viewsModel.Elements().empty() ? std::wstring{} : m_viewsModel.Elements().front().id;
        auto const selectedPackage = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [this](uve::ModelElement const& element)
            { return element.id == m_selectedElementId && element.kind == uve::ModelElementKind::Package; });
        if (selectedPackage != m_model.Elements().end())
        {
            std::wstring error;
            if (!m_viewsModel.EnsurePackagePath(selectedPackage->qualifiedName, packageId, error))
            {
                SetStatus(error);
                return;
            }
        }
        auto const index = ViewpointSelector().SelectedIndex();
        auto const& definitions = uve::BuiltinViewpoints();
        if (index < 0 || static_cast<std::size_t>(index) >= definitions.size())
        {
            SetStatus(L"Select a viewpoint before creating a view.");
            return;
        }
        std::wstring id, error;
        auto const name = L"View_" + std::to_wstring(m_viewsModel.Views().size() + 1);
        if (!m_viewsModel.AddView(packageId, name, definitions[static_cast<std::size_t>(index)].kind, id, error))
        {
            SetStatus(error);
            return;
        }
        m_layout.SetActiveView(id);
        m_isDirty = true;
        RenderModel();
        SetStatus(L"View created. Save the project and view layout to persist it.");
    }

    void MainWindow::OnViewSelectionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (m_isUpdatingUI) return;
        auto item = ViewSelector().SelectedItem().try_as<ComboBoxItem>();
        if (!item || !item.Tag()) return;
        m_layout.SetActiveView(std::wstring(unbox_value<hstring>(item.Tag()).c_str()));
        RenderModel();
        SetStatus(L"View selected. Use Save View to persist its layout and selection.");
    }

    bool MainWindow::SaveModel(bool saveAs)
    {
        auto path = m_model.Path();
        if (saveAs || path.empty())
        {
            if (!ChooseSavePath(path, path)) return false;
        }
        std::wstring error;
        if (!m_model.Save(path, error))
        {
            SetStatus(error);
            return false;
        }
        if (!m_viewsModel.Save(ViewsAndViewpointsPath(path), error))
        {
            SetStatus(L"Main model saved, but its views companion could not be saved: " + error);
            return false;
        }
        m_isDirty = false;
        if (!m_layout.Save(path, error))
        {
            SetStatus(L"Model saved, but view layout could not be saved: " + error);
            return false;
        }
        uve::ProjectWorkspaceMetadata metadata;
        if (!metadata.Save(path.parent_path(), path.stem().wstring(), path, error))
        {
            SetStatus(error);
            return false;
        }
        bool const recentSaved = RememberRecentProject(path);
        if (recentSaved) SetStatus(L"Saved " + path.filename().wstring() + L", ViewsAndViewpoints.sysml, and its view layout.");
        return true;
    }

    bool MainWindow::SaveView()
    {
        if (m_model.Path().empty())
        {
            SetStatus(L"Save the model file before saving its view layout.");
            return false;
        }
        std::wstring error;
        if (!m_layout.Save(m_model.Path(), error))
        {
            SetStatus(error);
            return false;
        }
        SetStatus(L"View layout saved separately from the SysML source and companion view model.");
        return true;
    }

    void MainWindow::OnExplorerSelectionChanged(TreeView const&, TreeViewSelectionChangedEventArgs const&)
    {
        if (m_isUpdatingUI) return;
        auto const selected = ModelExplorer().SelectedNode();
        if (!selected) return;
        auto const item = selected.Content().try_as<FrameworkElement>();
        if (!item) return;
        auto const tag = item.Tag();
        if (!tag)
        {
            m_selectedElementId.clear();
            RenderProperties();
            return;
        }
        auto const elementId = unbox_value<hstring>(tag);
        SelectElement(std::wstring(elementId.c_str()));
    }

    void MainWindow::SelectElement(std::wstring const& elementId)
    {
        auto const found = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&elementId](uve::ModelElement const& element)
        {
            return element.id == elementId;
        });
        if (found == m_model.Elements().end()) return;
        m_selectedElementId = elementId;
        RenderProperties();
    }

    void MainWindow::RenderProperties()
    {
        auto const element = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [this](uve::ModelElement const& candidate)
        {
            return candidate.id == m_selectedElementId;
        });
        if (element == m_model.Elements().end())
        {
            PropertiesEditor().Text(L"");
            PropertiesEditor().IsEnabled(false);
            return;
        }
        std::wstring text = L"# " + element->qualifiedName + L"\n";
        for (auto const& property : element->properties)
        {
            text += property.key + L"=" + property.value;
            if (!property.editable) text += L"  # read-only";
            text += L"\n";
        }
        PropertiesEditor().IsEnabled(true);
        PropertiesEditor().Text(hstring{ text });
    }

    void MainWindow::OnApplyPropertiesClicked(IInspectable const&, RoutedEventArgs const&)
    {
        auto const element = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [this](uve::ModelElement const& candidate)
            { return candidate.id == m_selectedElementId; });
        if (element == m_model.Elements().end())
        {
            SetStatus(L"Select a model element before applying property text.");
            return;
        }
        auto const input = std::wstring(PropertiesEditor().Text().c_str());
        std::vector<std::pair<std::wstring, std::wstring>> edits;
        std::size_t start = input.find(L'\n');
        if (start == std::wstring::npos) start = 0;
        else ++start;
        while (start < input.size())
        {
            auto end = input.find(L'\n', start);
            if (end == std::wstring::npos) end = input.size();
            auto const line = input.substr(start, end - start);
            auto const separator = line.find(L'=');
            if (separator != std::wstring::npos && (separator == 0 || line[separator - 1] != L' '))
            {
                auto const key = line.substr(0, separator);
                auto const property = std::find_if(element->properties.begin(), element->properties.end(), [&key](uve::ModelProperty const& candidate)
                    { return candidate.key == key; });
                if (property != element->properties.end() && property->editable)
                    edits.emplace_back(key, line.substr(separator + 1));
            }
            start = end + 1;
        }
        for (auto const& [key, value] : edits) ApplyPropertyEdit(m_selectedElementId, key, value);
    }

    void MainWindow::ApplyPropertyEdit(std::wstring const& elementId, std::wstring const& propertyKey, std::wstring const& value)
    {
        std::vector<std::pair<std::wstring, std::wstring>> idChanges;
        std::wstring error;
        if (!m_model.SetProperty(elementId, propertyKey, value, idChanges, error))
        {
            SetStatus(error);
            RenderProperties();
            return;
        }
        m_layout.RemapElementIds(idChanges);
        for (auto const& [oldId, newId] : idChanges)
        {
            if (m_selectedElementId == oldId) m_selectedElementId = newId;
        }
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Property updated. Save the model to persist the SysML source.");
    }

    void MainWindow::RenderModel()
    {
        m_isUpdatingUI = true;
        auto const active = std::find_if(m_viewsModel.Views().begin(), m_viewsModel.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); });
        auto const rules = active == m_viewsModel.Views().end() ? nullptr : &uve::RulesFor(active->viewpoint);
        bool const canConnectPorts = rules && rules->allowPortConnections;
        ViewSelector().Items().Clear();
        ComboBoxItem noView;
        noView.Content(box_value(L"No view"));
        noView.Tag(box_value(hstring{}));
        ViewSelector().Items().Append(noView);
        ViewSelector().SelectedItem(noView);
        for (auto const& view : m_viewsModel.Views())
        {
            ComboBoxItem item;
            item.Content(box_value(hstring{ view.name + L" (" + uve::RulesFor(view.viewpoint).name + L")" }));
            item.Tag(box_value(hstring{ view.id }));
            ViewSelector().Items().Append(item);
            if (view.id == m_layout.ActiveView()) ViewSelector().SelectedItem(item);
        }
        AddPackageTool().Opacity(!rules ? 1.0 : 0.45);
        AddPartTool().Opacity(!rules || rules->allowPart ? 1.0 : 0.45);
        AddPortTool().Opacity(1.0);
        AddActionFlowTool().Opacity(!rules || rules->allowActionFlow ? 1.0 : 0.45);
        AddActionParameterTool().Opacity(!rules || rules->allowActionParameter ? 1.0 : 0.45);
        auto included = [rules, canConnectPorts](uve::ModelElementKind kind)
        {
            if (kind == uve::ModelElementKind::ViewDefinition || kind == uve::ModelElementKind::ViewpointDefinition ||
                kind == uve::ModelElementKind::ViewUsage) return false;
            if (kind == uve::ModelElementKind::PortDefinition || kind == uve::ModelElementKind::PortUsage ||
                kind == uve::ModelElementKind::InterfaceDefinition || kind == uve::ModelElementKind::InterfaceUsage)
                return canConnectPorts && kind != uve::ModelElementKind::InterfaceUsage && uve::IncludesElement(*rules, kind);
            return rules && uve::IncludesElement(*rules, kind);
        };
        std::unordered_map<std::wstring, bool> expansion;
        if (!m_resetExplorerExpansion)
        {
            std::function<void(TreeViewNode const&)> rememberExpansion;
            rememberExpansion = [&expansion, &rememberExpansion](TreeViewNode const& node)
            {
                auto const header = node.Content().try_as<FrameworkElement>();
                if (header && header.Tag())
                    expansion.emplace(std::wstring(unbox_value<hstring>(header.Tag()).c_str()), node.IsExpanded());
                for (auto const& child : node.Children()) rememberExpansion(child);
            };
            for (auto const& root : ModelExplorer().RootNodes()) rememberExpansion(root);
        }
        m_resetExplorerExpansion = false;
        ModelExplorer().RootNodes().Clear();
        DiagramCanvas().Children().Clear();
        std::unordered_map<std::wstring, uve::ElementPosition> positions;
        std::size_t order{};
        bool selectedElementFound{};

        auto appendImports = [this](auto const& nodes, std::wstring const& ownerId)
        {
            for (auto const& entry : m_model.Imports())
            {
                if (entry.ownerId != ownerId) continue;
                TextBlock labelText;
                auto label = entry.declaration;
                label += entry.resolved ? L" (resolved)" : L" (unresolved)";
                labelText.Text(hstring{ label });
                labelText.TextWrapping(TextWrapping::Wrap);
                TextBlock icon;
                icon.Text(L"\u2192");
                icon.Width(16);
                icon.TextAlignment(TextAlignment::Center);
                icon.VerticalAlignment(VerticalAlignment::Center);
                labelText.Margin(Thickness{ 6, 0, 0, 0 });
                Grid header;
                ColumnDefinition iconColumn;
                iconColumn.Width(GridLength{ 16, GridUnitType::Pixel });
                header.ColumnDefinitions().Append(iconColumn);
                header.ColumnDefinitions().Append(ColumnDefinition{});
                header.Children().Append(icon);
                Grid::SetColumn(labelText, 1);
                header.Children().Append(labelText);
                auto detail = entry.diagnostic;
                if (entry.resolved)
                {
                    detail = entry.sourcePath.empty() ? L"Members resolved in the open file:" :
                        L"Members resolved in " + entry.sourcePath.wstring() + L":";
                    if (entry.resolvedIds.empty()) detail += L" (none)";
                    for (auto const& name : entry.resolvedNames) detail += L"\n" + name;
                    if (entry.sourcePath.empty()) for (auto const& id : entry.resolvedIds)
                    {
                        auto const member = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&id](uve::ModelElement const& element) { return element.id == id; });
                        if (member != m_model.Elements().end()) detail += L"\n" + member->qualifiedName;
                    }
                }
                ToolTipService::SetToolTip(header, box_value(hstring{ detail }));
                TreeViewNode node;
                node.Content(header);
                nodes.Append(node);
            }
        };

        std::function<void(TreeViewNode const&, std::wstring const&)> appendChildren;
        appendChildren = [this, &appendChildren, &selectedElementFound, &appendImports, &expansion](TreeViewNode const& parentItem, std::wstring const& parentId)
        {
            for (auto const& element : m_model.Elements())
            {
                if (element.parentId != parentId) continue;

                TreeViewNode node;
                auto const header = ExplorerHeader(element);
                ConfigureDragSource(header, L"tree", element.id);
                ConfigureDropTarget(header, element.id, false);
                ConfigureExplorerContextMenu(header, element,
                    [this](std::wstring const& id) { ShowAddView(id); },
                    [this](std::wstring const& id) { ShowAddElement(id); });
                node.Content(header);
                auto const state = expansion.find(element.id);
                node.IsExpanded(state == expansion.end() || state->second);
                parentItem.Children().Append(node);

                if (element.id == m_selectedElementId)
                {
                    ModelExplorer().SelectedNode(node);
                    selectedElementFound = true;
                }

                appendChildren(node, element.id);
            }
            appendImports(parentItem.Children(), parentId);
        };

        for (auto const& element : m_model.Elements())
        {
            if (included(element.kind)) positions.emplace(element.id, m_layout.Position(element.id, order++));
            if (!element.parentId.empty()) continue;

            TreeViewNode rootNode;
            auto const header = ExplorerHeader(element);
            ConfigureDragSource(header, L"tree", element.id);
            ConfigureDropTarget(header, element.id, false);
            ConfigureExplorerContextMenu(header, element,
                [this](std::wstring const& id) { ShowAddView(id); },
                [this](std::wstring const& id) { ShowAddElement(id); });
            rootNode.Content(header);
            auto const state = expansion.find(element.id);
            rootNode.IsExpanded(state == expansion.end() || state->second);
            ModelExplorer().RootNodes().Append(rootNode);
            if (element.id == m_selectedElementId)
            {
                ModelExplorer().SelectedNode(rootNode);
                selectedElementFound = true;
            }

            appendChildren(rootNode, element.id);
        }
        appendImports(ModelExplorer().RootNodes(), L"");

        std::size_t hiddenFlows{};
        for (auto const& flow : m_model.Flows())
        {
            if (!rules || !rules->includeFlows) continue;
            auto const from = positions.find(flow.fromId);
            auto const to = positions.find(flow.toId);
            if (from == positions.end() || to == positions.end()) { ++hiddenFlows; continue; }
            Microsoft::UI::Xaml::Shapes::Line line;
            line.X1(from->second.x + 220.0);
            line.Y1(from->second.y + 48.0);
            line.X2(to->second.x);
            line.Y2(to->second.y + 48.0);
            line.Stroke(Microsoft::UI::Xaml::Media::SolidColorBrush(Windows::UI::Color{ 255, 75, 96, 115 }));
            line.StrokeThickness(2.0);
            line.IsHitTestVisible(false);
            DiagramCanvas().Children().Append(line);
        }
        if (canConnectPorts)
        {
            for (auto const& connection : m_model.Interfaces())
            {
                auto const from = positions.find(connection.fromId);
                auto const to = positions.find(connection.toId);
                if (from == positions.end() || to == positions.end()) continue;
                Microsoft::UI::Xaml::Shapes::Line line;
                line.X1(from->second.x + 220.0);
                line.Y1(from->second.y + 48.0);
                line.X2(to->second.x);
                line.Y2(to->second.y + 48.0);
                line.Stroke(Microsoft::UI::Xaml::Media::SolidColorBrush(Windows::UI::Color{ 255, 0, 100, 145 }));
                line.StrokeThickness(2.0);
                line.IsHitTestVisible(false);
                DiagramCanvas().Children().Append(line);
                auto const interfaceElement = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&connection](uve::ModelElement const& element) { return element.id == connection.id; });
                if (interfaceElement != m_model.Elements().end())
                {
                    Button label;
                    label.Content(box_value(hstring{ interfaceElement->name }));
                    Canvas::SetLeft(label, (line.X1() + line.X2()) / 2);
                    Canvas::SetTop(label, (line.Y1() + line.Y2()) / 2);
                    label.Click([this, id = connection.id](IInspectable const&, RoutedEventArgs const&) { SelectElement(id); });
                    DiagramCanvas().Children().Append(label);
                }
            }
        }

        for (auto const& element : m_model.Elements())
        {
            if (!included(element.kind)) continue;
            auto const position = positions.at(element.id);
            StackPanel content;
            content.Spacing(4.0);
            TextBlock title;
            title.Text(hstring{ element.name });
            title.FontSize(16.0);
            title.FontWeight(Microsoft::UI::Text::FontWeights::SemiBold());
            TextBlock subtitle;
            subtitle.Text(hstring{ KindLabel(element.kind) });
            subtitle.FontSize(12.0);
            content.Children().Append(title);
            content.Children().Append(subtitle);
            Border connectHandle{ nullptr };
            if (canConnectPorts && element.kind == uve::ModelElementKind::PortUsage)
            {
                connectHandle = Border{};
                TextBlock caption;
                caption.Text(L"Connect");
                caption.FontSize(12);
                connectHandle.Child(caption);
                connectHandle.Padding(Thickness{ 5, 2, 5, 2 });
                connectHandle.HorizontalAlignment(HorizontalAlignment::Left);
                connectHandle.BorderBrush(Microsoft::UI::Xaml::Media::SolidColorBrush(Windows::UI::Color{ 255, 0, 100, 145 }));
                connectHandle.BorderThickness(Thickness{ 1, 1, 1, 1 });
                ConfigureDragSource(connectHandle, L"port-link", element.id);
                content.Children().Append(connectHandle);
            }

            Border card;
            card.Width(220.0);
            card.Padding(Thickness{ 12.0, 10.0, 12.0, 10.0 });
            card.CornerRadius(CornerRadius{ 6.0 });
            card.Background(Microsoft::UI::Xaml::Media::SolidColorBrush(ElementColor(element.kind)));
            card.BorderBrush(Microsoft::UI::Xaml::Media::SolidColorBrush(Windows::UI::Color{ 255, 112, 128, 144 }));
            card.BorderThickness(Thickness{ 1.0, 1.0, 1.0, 1.0 });
            card.Child(content);
            card.Tag(box_value(hstring{ element.id }));
            Canvas::SetLeft(card, position.x);
            Canvas::SetTop(card, position.y);

            auto const id = element.id;
            card.PointerPressed([this, id, connectHandle](IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args)
            {
                auto origin = args.OriginalSource().try_as<DependencyObject>();
                while (origin && connectHandle)
                {
                    if (origin == connectHandle) return;
                    origin = Microsoft::UI::Xaml::Media::VisualTreeHelper::GetParent(origin);
                }
                SelectElement(id);
                m_draggedElement = sender.as<FrameworkElement>();
                m_draggedElementId = id;
                auto const point = args.GetCurrentPoint(DiagramCanvas()).Position();
                m_dragPointerStartX = point.X;
                m_dragPointerStartY = point.Y;
                m_dragElementStartX = Canvas::GetLeft(m_draggedElement);
                m_dragElementStartY = Canvas::GetTop(m_draggedElement);
                m_isDragging = true;
                m_draggedElement.CapturePointer(args.Pointer());
                args.Handled(true);
            });
            card.PointerMoved([this](IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args)
            {
                if (!m_isDragging || !m_draggedElement) return;
                auto const point = args.GetCurrentPoint(DiagramCanvas()).Position();
                auto const x = (std::max)(0.0, m_dragElementStartX + point.X - m_dragPointerStartX);
                auto const y = (std::max)(0.0, m_dragElementStartY + point.Y - m_dragPointerStartY);
                Canvas::SetLeft(m_draggedElement, x);
                Canvas::SetTop(m_draggedElement, y);
                m_layout.SetPosition(m_draggedElementId, { x, y });
            });
            card.PointerReleased([this](IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&)
            {
                if (m_draggedElement) m_draggedElement.ReleasePointerCaptures();
                m_draggedElement = nullptr;
                m_draggedElementId.clear();
                m_isDragging = false;
                RenderModel();
                SetStatus(L"View layout changed. Use Save View to persist the new positions.");
            });
            DiagramCanvas().Children().Append(card);
        }
        std::wstring notice = rules ? L"" : L"Create or select a view to display model elements.";
        if (rules && !rules->includeFlows)
            notice = L"Part relationships and ownership edges are not yet parsed or rendered.";
        if (hiddenFlows) notice += L" " + std::to_wstring(hiddenFlows) + L" flow(s) have endpoints outside this view.";
        for (auto const& diagnostic : m_model.Diagnostics())
        {
            if (diagnostic.find(L"Unresolved relationship:") == 0 ||
                diagnostic.find(L"Unresolved interface endpoints:") == 0 ||
                diagnostic.find(L"Unsupported view definition for ") == 0 ||
                diagnostic.find(L"Duplicate view or viewpoint name:") == 0 ||
                diagnostic.find(L"Missing uniqueID metadata:") == 0 ||
                diagnostic.find(L"Invalid or repeated uniqueID metadata:") == 0 ||
                diagnostic.find(L"Duplicate uniqueID:") == 0) notice += L" " + diagnostic;
        }
        ViewNotice().Text(hstring{ notice });
        if (!selectedElementFound) m_selectedElementId.clear();
        m_isUpdatingUI = false;
        RenderProperties();
    }

    void MainWindow::SetStatus(std::wstring const& text)
    {
        StatusText().Text(hstring{ text });
    }

    int32_t MainWindow::MyProperty()
    {
        throw hresult_not_implemented();
    }

    void MainWindow::MyProperty(int32_t /* value */)
    {
        throw hresult_not_implemented();
    }
}
