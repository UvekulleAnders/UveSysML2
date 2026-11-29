#include "pch.h"
#include "MainWindow.xaml.h"
#include "UveVersion.h"
#include <commdlg.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Text.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.UI.h>
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "Comdlg32.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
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
            kind == uve::ModelElementKind::InterfaceUsage;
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
        label.Text(hstring{ element.name });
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

    bool ChooseOpenPath(std::filesystem::path& path)
    {
        std::array<wchar_t, 32768> fileName{};
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.lpstrFilter = L"SysML files (*.sysml)\0*.sysml\0All files (*.*)\0*.*\0\0";
        dialog.lpstrFile = fileName.data();
        dialog.nMaxFile = static_cast<DWORD>(fileName.size());
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&dialog)) return false;
        path = std::filesystem::path(fileName.data());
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
}

namespace winrt::UveSysML2::implementation
{
    MainWindow::MainWindow()
    {
        InitializeComponent();
        auto tool = [this](Button const& button, std::wstring const& labelText, std::wstring const& kind, uve::ModelElementKind iconKind)
        {
            TextBlock label;
            label.Text(hstring{ labelText });
            label.Margin(Thickness{ 8, 0, 0, 0 });
            StackPanel content;
            content.Orientation(Orientation::Horizontal);
            content.Children().Append(ExplorerIcon(iconKind, label));
            content.Children().Append(label);
            button.Content(content);
            Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(button, hstring{ labelText });
            ConfigureDragSource(button, kind, L"");
        };
        tool(AddPackageButton(), L"Package", L"package", uve::ModelElementKind::Package);
        tool(AddPartButton(), L"Part (definition and usage)", L"part", uve::ModelElementKind::PartDefinition);
        tool(AddPortButton(), L"Port", L"port-tool", uve::ModelElementKind::PortUsage);
        tool(AddActionFlowButton(), L"Action flow", L"action", uve::ModelElementKind::ActionDefinition);
        tool(AddActionParameterButton(), L"Input parameter", L"parameter", uve::ModelElementKind::ActionParameter);
        ConfigureDropTarget(DiagramCanvas(), L"", true);
        for (auto const& rule : uve::BuiltinViewpoints()) ViewpointSelector().Items().Append(box_value(hstring{ rule.name }));
        ViewpointSelector().SelectedIndex(0);
        m_model.NewModel();
        RenderModel();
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
        std::vector<std::wstring> previousIds;
        if (canvas)
            for (auto const& element : m_model.Elements()) previousIds.push_back(element.id);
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
        auto const active = std::find_if(m_model.Views().begin(), m_model.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); });
        auto const rules = active == m_model.Views().end() ? nullptr : &uve::RulesFor(active->viewpoint);
        if (canvas && !rules)
        {
            SetStatus(L"Create or select a view before dropping onto the diagram.");
            return;
        }
        bool const canConnect = rules && (rules->kind == uve::ViewpointKind::StaticStructure || rules->kind == uve::ViewpointKind::Behaviour);
        auto find = [this](std::wstring const& id)
        {
            return std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&id](uve::ModelElement const& element) { return element.id == id; });
        };
        auto source = find(sourceId);
        auto target = find(destination);
        std::wstring error;
        std::wstring createdId;
        bool success = false;
        if ((kind == L"port-link" || kind == L"tree") && source != m_model.Elements().end() &&
            source->kind == uve::ModelElementKind::PortUsage && target != m_model.Elements().end() && target->kind == uve::ModelElementKind::PortUsage)
        {
            if (!canConnect) error = L"Interfaces can only be created in a Static structure or Behaviour view.";
            else success = m_model.AddInterface(sourceId, destination, error);
        }
        else if (kind == L"tree" && canvas)
        {
            if (source == m_model.Elements().end()) error = L"The dragged element no longer exists.";
            else if (source->kind == uve::ModelElementKind::PortDefinition)
            {
                if (!canConnect) error = L"Ports are available in Static structure or Behaviour views.";
                else success = m_model.InstantiatePortDefinition(sourceId, destination, createdId, error);
                if (success)
                {
                    auto const created = find(createdId);
                    if (created != m_model.Elements().end())
                    {
                        auto const inherited = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&destination, &created](uve::ModelElement const& element)
                            { return element.parentId == destination && element.name == created->name && element.inherited; });
                        if (inherited != m_model.Elements().end()) createdId = inherited->id;
                    }
                }
            }
            else if (rules && ((source->kind == uve::ModelElementKind::PartDefinition && !uve::IncludesElement(*rules, uve::ModelElementKind::PartUsage)) ||
                (source->kind == uve::ModelElementKind::ActionDefinition && !uve::IncludesElement(*rules, uve::ModelElementKind::ActionUsage))))
                error = L"This definition cannot be instantiated in the selected view.";
            else success = m_model.InstantiateDefinition(sourceId, createdId, error);
        }
        else if (kind == L"tree" && !canvas)
        {
            std::vector<std::pair<std::wstring, std::wstring>> changes;
            success = m_model.MoveElement(sourceId, destination, changes, error);
            if (success)
            {
                m_layout.RemapElementIds(changes);
                for (auto const& [oldId, newId] : changes)
                    if (m_selectedElementId == oldId) m_selectedElementId = newId;
            }
        }
        else if (kind == L"port-tool")
        {
            if (canvas && !canConnect) error = L"Ports are available in Static structure or Behaviour views.";
            else success = m_model.CreatePort(destination, error);
        }
        else
        {
            if (destination.empty())
            {
                auto const root = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [](uve::ModelElement const& element)
                    { return element.kind == uve::ModelElementKind::Package && element.parentId.empty(); });
                if (root != m_model.Elements().end()) destination = root->id;
            }
            if (kind == L"package") success = m_model.AddPackage(destination, error);
            else if (kind == L"part" || kind == L"action") success = m_model.AddToPackage(destination, kind == L"action", error);
            else if (kind == L"parameter")
            {
                success = m_model.AddActionParameter(destination);
                if (!success) error = L"Drop the parameter onto an action definition or usage.";
            }
            else error = L"Drop a port onto another port to create an interface.";
        }
        if (!success)
        {
            SetStatus(error);
            return;
        }
        if (canvas && createdId.empty() && (kind == L"part" || kind == L"action" || kind == L"port-tool"))
        {
            auto const desiredKind = kind == L"part" ? uve::ModelElementKind::PartDefinition :
                kind == L"action" ? uve::ModelElementKind::ActionDefinition : uve::ModelElementKind::PortUsage;
            auto const created = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&previousIds, desiredKind, &destination, &kind](uve::ModelElement const& element)
                { return element.kind == desiredKind && std::find(previousIds.begin(), previousIds.end(), element.id) == previousIds.end() &&
                    (kind != L"port-tool" || element.parentId == destination); });
            if (created != m_model.Elements().end()) createdId = created->id;
            else if (kind == L"port-tool")
            {
                auto const port = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [&previousIds](uve::ModelElement const& element)
                    { return element.kind == uve::ModelElementKind::PortUsage && std::find(previousIds.begin(), previousIds.end(), element.id) == previousIds.end(); });
                if (port != m_model.Elements().end()) createdId = port->id;
            }
        }
        if (!createdId.empty()) m_layout.SetPosition(createdId, { point.X, point.Y });
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Model updated. Save the model to persist the change.");
    }

    void MainWindow::OnNewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        m_model.NewModel();
        m_resetExplorerExpansion = true;
        m_layout.Clear();
        m_selectedElementId.clear();
        m_isDirty = false;
        RenderModel();
        SetStatus(L"New model. Add elements with the toolbox, then save the .sysml file.");
    }

    void MainWindow::OnAboutClicked(IInspectable const&, RoutedEventArgs const&)
    {
        std::wstring const packageVersion = UVE_PACKAGE_VERSION;
        auto const first = packageVersion.find(L'.');
        auto const second = packageVersion.find(L'.', first + 1);
        auto const third = packageVersion.find(L'.', second + 1);
        ContentDialog dialog;
        dialog.XamlRoot(Content().as<FrameworkElement>().XamlRoot());
        dialog.Title(box_value(L"About UveSysML2"));
        dialog.Content(box_value(hstring{ L"Version " + packageVersion.substr(0, second) +
            L"\nBuild " + packageVersion.substr(second + 1, third - second - 1) +
            L"\nBuild date " UVE_BUILD_DATE }));
        dialog.CloseButtonText(L"Close");
        dialog.ShowAsync();
    }

    void MainWindow::OnOpenClicked(IInspectable const&, RoutedEventArgs const&)
    {
        std::filesystem::path path;
        if (!ChooseOpenPath(path)) return;
        uve::SysMLModel loadedModel;
        std::wstring error;
        if (!loadedModel.Open(path, error))
        {
            SetStatus(error);
            return;
        }
        m_model = std::move(loadedModel);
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
            SetStatus(message);
        }
        m_isDirty = false;
        if (!m_layout.ActiveView().empty() && std::none_of(m_model.Views().begin(), m_model.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); }))
        {
            m_layout.SetActiveView(L"");
            SetStatus(L"The saved active view is not present in this model; no view is selected.");
        }
        RenderModel();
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

    void MainWindow::OnCreateViewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        auto const index = ViewpointSelector().SelectedIndex();
        auto const& definitions = uve::BuiltinViewpoints();
        if (index < 0 || static_cast<std::size_t>(index) >= definitions.size())
        {
            SetStatus(L"Select a viewpoint before creating a view.");
            return;
        }
        std::wstring id, error;
        if (!m_model.AddView(definitions[static_cast<std::size_t>(index)].kind, id, error))
        {
            SetStatus(error);
            return;
        }
        m_layout.SetActiveView(id);
        m_isDirty = true;
        RenderModel();
        SetStatus(L"View created. Save the model and view layout to persist it.");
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
        m_isDirty = false;
        if (!m_layout.Save(path, error))
        {
            SetStatus(L"Model saved, but view layout could not be saved: " + error);
            return false;
        }
        SetStatus(L"Saved " + path.filename().wstring() + L" and its view layout.");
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
        SetStatus(L"View layout saved separately from the SysML source.");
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
        RightPaneTabs().SelectedIndex(1);
        RenderProperties();
    }

    void MainWindow::RenderProperties()
    {
        PropertiesPanel().Children().Clear();
        auto const element = std::find_if(m_model.Elements().begin(), m_model.Elements().end(), [this](uve::ModelElement const& candidate)
        {
            return candidate.id == m_selectedElementId;
        });
        if (element == m_model.Elements().end())
        {
            TextBlock prompt;
            prompt.Text(L"Select a model element to inspect its properties.");
            prompt.TextWrapping(TextWrapping::Wrap);
            PropertiesPanel().Children().Append(prompt);
            return;
        }

        TextBlock heading;
        heading.Text(hstring{ element->qualifiedName });
        heading.FontSize(16.0);
        heading.FontWeight(Microsoft::UI::Text::FontWeights::SemiBold());
        heading.TextWrapping(TextWrapping::Wrap);
        PropertiesPanel().Children().Append(heading);

        for (auto const& property : element->properties)
        {
            StackPanel row;
            row.Spacing(4.0);
            if (property.type == uve::ModelPropertyType::Boolean)
            {
                ToggleSwitch editor;
                editor.Header(box_value(hstring{ property.label }));
                editor.IsOn(property.value == L"true");
                auto const elementId = element->id;
                auto const propertyKey = property.key;
                editor.Toggled([this, elementId, propertyKey](IInspectable const& sender, RoutedEventArgs const&)
                {
                    ApplyPropertyEdit(elementId, propertyKey, sender.as<ToggleSwitch>().IsOn() ? L"true" : L"false");
                });
                row.Children().Append(editor);
            }
            else
            {
                TextBlock label;
                label.Text(hstring{ property.label });
                row.Children().Append(label);
                if (property.editable)
                {
                    TextBox editor;
                    editor.Text(hstring{ property.value });
                    editor.HorizontalAlignment(HorizontalAlignment::Stretch);
                    if (property.type == uve::ModelPropertyType::Reference) editor.PlaceholderText(L"Enter a type name");
                    auto const elementId = element->id;
                    auto const propertyKey = property.key;
                    editor.LostFocus([this, elementId, propertyKey](IInspectable const& sender, RoutedEventArgs const&)
                    {
                        auto const text = sender.as<TextBox>().Text();
                        ApplyPropertyEdit(elementId, propertyKey, std::wstring(text.c_str()));
                    });
                    row.Children().Append(editor);
                }
                else
                {
                    TextBlock value;
                    value.Text(hstring{ property.value });
                    value.TextWrapping(TextWrapping::Wrap);
                    row.Children().Append(value);
                }
            }
            PropertiesPanel().Children().Append(row);
        }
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
        auto const active = std::find_if(m_model.Views().begin(), m_model.Views().end(), [this](uve::ModelView const& view)
            { return view.id == m_layout.ActiveView(); });
        auto const rules = active == m_model.Views().end() ? nullptr : &uve::RulesFor(active->viewpoint);
        bool const canConnectPorts = rules && (rules->kind == uve::ViewpointKind::StaticStructure || rules->kind == uve::ViewpointKind::Behaviour);
        ViewSelector().Items().Clear();
        ComboBoxItem noView;
        noView.Content(box_value(L"No view"));
        noView.Tag(box_value(hstring{}));
        ViewSelector().Items().Append(noView);
        ViewSelector().SelectedItem(noView);
        for (auto const& view : m_model.Views())
        {
            ComboBoxItem item;
            item.Content(box_value(hstring{ view.name + L" (" + uve::RulesFor(view.viewpoint).name + L")" }));
            item.Tag(box_value(hstring{ view.id }));
            ViewSelector().Items().Append(item);
            if (view.id == m_layout.ActiveView()) ViewSelector().SelectedItem(item);
        }
        AddPackageButton().IsEnabled(!rules);
        AddPartButton().IsEnabled(!rules || rules->allowPart);
        AddPortButton().IsEnabled(true);
        AddActionFlowButton().IsEnabled(!rules || rules->allowActionFlow);
        AddActionParameterButton().IsEnabled(!rules || rules->allowActionParameter);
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
                    detail = L"Members resolved in the open file:";
                    if (entry.resolvedIds.empty()) detail += L" (none)";
                    for (auto const& id : entry.resolvedIds)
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
