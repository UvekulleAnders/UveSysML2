#include "pch.h"
#include "MainWindow.xaml.h"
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
        case uve::ModelElementKind::ViewpointDefinition: return L"Viewpoint Definition";
        case uve::ModelElementKind::ViewDefinition: return L"View Definition";
        case uve::ModelElementKind::ViewUsage: return L"View";
        }
        return L"Element";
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
        for (auto const& rule : uve::BuiltinViewpoints()) ViewpointSelector().Items().Append(box_value(hstring{ rule.name }));
        ViewpointSelector().SelectedIndex(0);
        m_model.NewModel();
        RenderModel();
    }

    void MainWindow::OnNewClicked(IInspectable const&, RoutedEventArgs const&)
    {
        m_model.NewModel();
        m_layout.Clear();
        m_selectedElementId.clear();
        m_isDirty = false;
        RenderModel();
        SetStatus(L"New model. Add elements with the toolbox, then save the .sysml file.");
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
            SetStatus(L"The saved active view is not present in this model; showing all elements.");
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

    void MainWindow::OnAddPartClicked(IInspectable const&, RoutedEventArgs const&)
    {
        m_model.AddPart();
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Part definition and usage added. Save the model to write the .sysml file.");
    }

    void MainWindow::OnAddPackageClicked(IInspectable const&, RoutedEventArgs const&)
    {
        std::wstring error;
        if (!m_model.AddPackage(m_selectedElementId, error))
        {
            SetStatus(error);
            return;
        }
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Package added. Save the model to persist the SysML source.");
    }

    void MainWindow::OnAddActionFlowClicked(IInspectable const&, RoutedEventArgs const&)
    {
        m_model.AddActionFlow();
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Action definition with two ordered steps added. Save the model to write the .sysml file.");
    }

    void MainWindow::OnAddActionParameterClicked(IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_model.AddActionParameter(m_selectedElementId))
        {
            SetStatus(L"Select an action definition or action usage before adding a parameter.");
            return;
        }
        m_isDirty = true;
        RenderModel();
        SetStatus(L"Input parameter added to the selected action.");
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
        ViewSelector().Items().Clear();
        ComboBoxItem all;
        all.Content(box_value(L"All elements"));
        all.Tag(box_value(hstring{}));
        ViewSelector().Items().Append(all);
        ViewSelector().SelectedItem(all);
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
        AddActionFlowButton().IsEnabled(!rules || rules->allowActionFlow);
        AddActionParameterButton().IsEnabled(!rules || rules->allowActionParameter);
        auto included = [rules](uve::ModelElementKind kind)
        {
            if (kind == uve::ModelElementKind::ViewDefinition || kind == uve::ModelElementKind::ViewpointDefinition ||
                kind == uve::ModelElementKind::ViewUsage) return false;
            return !rules || uve::IncludesElement(*rules, kind);
        };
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
                TextBlock header;
                auto label = entry.declaration;
                label += entry.resolved ? L" (resolved)" : L" (unresolved)";
                header.Text(hstring{ label });
                header.TextWrapping(TextWrapping::Wrap);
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
        appendChildren = [this, &appendChildren, &selectedElementFound, &appendImports](TreeViewNode const& parentItem, std::wstring const& parentId)
        {
            for (auto const& element : m_model.Elements())
            {
                if (element.parentId != parentId) continue;

                auto label = element.kind == uve::ModelElementKind::Package
                    ? L"[Package] " + element.name
                    : KindLabel(element.kind) + L"  " + element.name;
                TreeViewNode node;
                TextBlock header;
                header.Text(hstring{ label });
                header.TextWrapping(TextWrapping::Wrap);
                node.Content(header);
                header.Tag(box_value(hstring{ element.id }));
                node.IsExpanded(true);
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

            auto label = element.kind == uve::ModelElementKind::Package
                ? L"[Package] " + element.name
                : KindLabel(element.kind) + L"  " + element.name;
            TreeViewNode rootNode;
            TextBlock header;
            header.Text(hstring{ label });
            header.TextWrapping(TextWrapping::Wrap);
            rootNode.Content(header);
            header.Tag(box_value(hstring{ element.id }));
            rootNode.IsExpanded(true);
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
            if (rules && !rules->includeFlows) continue;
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
            card.PointerPressed([this, id](IInspectable const& sender, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args)
            {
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
        std::wstring notice;
        if (rules && !rules->includeFlows)
            notice = L"Part relationships and ownership edges are not yet parsed or rendered.";
        if (hiddenFlows) notice += L" " + std::to_wstring(hiddenFlows) + L" flow(s) have endpoints outside this view.";
        for (auto const& diagnostic : m_model.Diagnostics())
        {
            if (diagnostic.find(L"Unresolved relationship:") == 0 ||
                diagnostic.find(L"Unsupported view definition for ") == 0 ||
                diagnostic.find(L"Duplicate view or viewpoint name:") == 0) notice += L" " + diagnostic;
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
