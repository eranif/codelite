#pragma once

#include "UI/PropertiesView/aui_pane_info_list_view.h"
#include "UI/PropertiesView/sizer_flags_list_view.h"
#include "UI/PropertiesView/styles_sheet_list_view.h"
#include "clTreeCtrl.h"
#include "cl_command_event.h"
#include "gui.hpp"
#include "wxc_edit_manager.h"
#include "wxc_widget.h"

#include <wx/aui/auibar.h>
#include <wx/treectrl.h>

class EventsEditorPane;
class EventsEditorDlg;
class MainFrame;
class PropertiesSheet;
class ToolBoxPanel;

extern const wxEventType wxEVT_UPDATE_PREVIEW;
extern const wxEventType wxEVT_UPDATE_EVENTSEDITORPANE;
wxDECLARE_EVENT(wxEVT_EVENTS_PROPERTIES_UPDATED, wxCommandEvent);
wxDECLARE_EVENT(wxEVT_WXC_CMD_BATCH_GENERATE_CODE, wxCommandEvent);
extern const wxEventType wxEVT_PROPERTIES_MODIFIED;
extern const wxEventType wxEVT_PROJECT_METADATA_MODIFIED;
extern const wxEventType wxEVT_WXGUI_PROJECT_CLOSED;
extern const wxEventType wxEVT_WXGUI_PROJECT_LOADED;
extern const wxEventType wxEVT_WXGUI_PROJECT_SAVED;
extern const wxEventType wxEVT_CLOSE_PREVIEW;
extern const wxEventType wxEVT_PREVIEW_CLOSED;
extern const wxEventType wxEVT_PREVIEW_CTRL_SELECTED;
extern const wxEventType wxEVT_PREVIEW_BOOKPAGE_SELECTED;
extern const wxEventType wxEVT_PREVIEW_RIBBON_PAGE_SELECTED;
extern const wxEventType wxEVT_REFRESH_DESIGNER;
extern const wxEventType wxEVT_REFRESH_PROPERTIES_VIEW;
extern const wxEventType wxEVT_WXC_PROJECT_LOADED;
extern const wxEventType wxEVT_WXC_SELECT_TREE_TLW;
extern const wxEventType wxEVT_WXC_CODE_PREVIEW_PAGE_CHANGED;

extern const wxEventType wxEVT_WXC_CMD_GENERATE_CODE;
extern const wxEventType wxEVT_WXC_OPEN_PROJECT;
extern const wxEventType wxEVT_WXC_SAVE_PROJECT;
extern const wxEventType wxEVT_WXC_CLOSE_PROJECT;
extern const wxEventType wxEVT_TREE_ITEM_SELECTED;
extern const wxEventType wxEVT_SHOW_CONTEXT_MENU;
extern const wxEventType wxEVT_DELETE_CONTROL;

enum class InteractionMode : bool { HideDialogs, ShowDialogs };
enum class SaveMode : bool { SaveBeforeGeneration, DontSave };

class GUICraftItemData : public wxTreeItemData
{
public:
    wxcWidget* m_wxcWidget;

    explicit GUICraftItemData(wxcWidget* w)
        : m_wxcWidget(w)
    {
    }
    ~GUICraftItemData() override
    {
        if (m_wxcWidget) {
            delete m_wxcWidget;
            m_wxcWidget = nullptr;
        }
    }
};

class GUICraftMainPanel : public GUICraftMainPanelBase
{
    friend class PropertiesSheet;
    friend class wxcEditManager;

    PropertiesSheet* m_propertiesPage;
    ToolBoxPanel* m_toolBox;
    wxAuiToolBar* m_mainToolBar;
    wxcWidget* m_clipboardItem;
    wxTreeItemId m_draggedItem;
    bool m_previewAlive;
    clTreeCtrl* m_treeControls;
    MainFrame* m_mainFrame;
    StylesSheetListView m_styles;
    SizerFlagsListView m_sizerFlags;
    AuiPaneInfoListView m_auiPaneInfo;

public:
    enum { kGenCodeForPreview = 0x00000001, kGenCodeSelectionOnly = 0x00000002 };

    static GUICraftMainPanel* m_MainPanel;
    wxWindow* GetTopFrame() const;

    bool IsPreviewAlive() const { return m_previewAlive; }

    DesignerPanel* GetDesignerPanel() const { return m_dp; }

    wxStyledTextCtrl* GetPreviewEditor() const;

protected:
    void OnSizerFlagsUpdateUI(wxUpdateUIEvent& event) override;
    void OnAuiPaneInfoChanged(wxPropertyGridEvent& event) override;
    void OnSizerFlagsChanged(wxPropertyGridEvent& event) override;
    void OnStylesChanged(wxPropertyGridEvent& event) override;
    virtual void OnNewFormUI(wxUpdateUIEvent& event);
    void OnCppBookPageChanged(wxAuiNotebookEvent& event) override;
    void OnPageChanged(wxAuiNotebookEvent& event) override;

    void DoDismissFindBar();
    bool IsTreeViewSelected() const;
    bool IsPropertyGridPropertySelected() const;
    void DoSelectItemByName(const wxString& name, const wxString& parentTLW);
    void DoRefresh(int eventType);
    void DoUpdatePropertiesView();
    void DoUpdateSizerFlags(wxcWidget* data);
    void DoUpdateStyleFlags(wxcWidget* data);
    void DoUpdatePropertiesFlags(wxcWidget* data);
    void DoUnsetItemData(const wxTreeItemId& item);
    void DoFindName(const wxTreeItemId& parent, const wxString& name, wxTreeItemId& item);
    void DoInsertControl(wxcWidget* control, wxcWidget* parent, int insertType, int imgId);
    void DoPasteOrDuplicate(wxcWidget* source, wxcWidget* target, bool duplicating);
    void DoMoveToplevelWindow(wxcWidget* tlw, int direction);
    size_t DoFindPropertiesPage(wxWindow* win);
    void DoShowPropertiesPage(wxWindow* win, const wxString& text, bool show);
    void DoUpdateCppPreview();

    /**
     * @brief check if we can place source inside target (or next to it)
     */
    bool DoCheckInsert(wxcWidget* source, wxcWidget* target) const;
    wxTreeItemId DoGetTopLevelTreeItem() const;
    void NotifyPreviewChanged(int eventType = wxEVT_UPDATE_PREVIEW);
    wxString GetStyleFromGuiID(int guiId) const;

    void Clear();
    void DoBuildTree(wxTreeItemId& itemToSelect,
                     wxcWidget* wrapper,
                     const wxTreeItemId& parent,
                     const wxTreeItemId& beforeItem = wxTreeItemId(),
                     bool insertBefore = true);
    void ExpandToItem(const wxString& name, wxTreeItemId& searchFromItem); // Find and select the named item, starting
                                                                           // looking from branch searchFromItem (in
                                                                           // case of a name-clash)
    wxTreeItemId DoFindBestSelection(const wxTreeItemId& item);
    bool DoUpdateNotebookSelection(const wxTreeItemId& item);

    void DoInsertBefore(const wxTreeItemId& sourceItem,
                        const wxTreeItemId& targetItem,
                        wxcWidget* sourceItemData = nullptr,
                        bool insertBefore = true);
    void
    DoAppendItem(const wxTreeItemId& sourceItem, const wxTreeItemId& targetItem, wxcWidget* sourceItemData = nullptr);
    void DoChangeOrInsertIntoSizer(int id);
    wxArrayString GetCustomControlsUsed() const;
    wxTreeItemId DoFindItemByWxcWidget(wxcWidget* widget, const wxTreeItemId& item) const;

public:
    /**
     * @brief generate the code for the current project
     * @param interactionMode disable or show all dialog messages
     * @param save if set to On, save before generation
     */
    void DoGenerateCode(InteractionMode interactionMode, SaveMode save);

    GUICraftMainPanel(wxWindow* parent, MainFrame* mainFrame, clTreeCtrl* treeView);
    ~GUICraftMainPanel() override;
    void Retranslate() override;
    /**
     * @brief batch generate the code for a list of wxC files
     * @param files
     */
    void BatchGenerate(const wxArrayString& files);

    State::Ptr_t CurrentState();
    GUICraftItemData* GetSelItemData();
    wxSplitterWindow* GetMainSplitter() { return m_mainSplitter; }
    wxcWidget* GetActiveWizardPage() const;
    wxcWidget* GetActiveTopLevelWin() const;
    wxcWidget* DoGetItemData(const wxTreeItemId& item) const;
    bool GenerateCppOutput(wxString& cpp,
                           wxString& header,
                           wxArrayString& headers,
                           wxStringMap_t& additionalFiles,
                           size_t flags = 0) const;
    void GenerateXrcOutput(wxString& output, size_t flags = 0) const;
    /**
     * @brief save the tree to the file system
     * @param filename
     */
    JSONItem ToJSON(const wxTreeItemId& fromItem = wxTreeItemId());
    void LoadProject(const wxFileName& fn, const wxString& fileContent, bool lightLoad = false);
    /// Load the current project file again from the disk. Unsaved changes are discarded (the caller should ask first)
    /// @return false if no project is loaded, the file could not be read, or its content is not a complete project
    /// (an error message is shown, and the current project is not changed)
    bool ReloadProject();

    void OnMenu(wxTreeEvent& event);
    void OnShowContextMenu(wxCommandEvent& e);
    void AddCustomControl(int controlId);

    DECLARE_EVENT_TABLE()
    void OnRefreshPropertiesView(wxCommandEvent& e);
    void OnSaveProject(wxCommandEvent& e);
    void OnOpenProject(wxCommandEvent& e);
    void OnCloseProject(wxCommandEvent& e);
    void OnGenerateCode(wxCommandEvent& e);
    void OnBatchGenerateCode(wxCommandEvent& e);
    void OnGenerateCodeMenu(wxAuiToolBarEvent& e);
    void OnCodeGenerationTypeChanged(wxCommandEvent& event);
    void OnNewControl(wxCommandEvent& e);
    void OnChangeSizerType(wxCommandEvent& e);
    void OnInsertIntoSizer(wxCommandEvent& e);
    void OnNewCustomControlMenu(wxCommandEvent& e);
    void OnNewCustomControl(wxCommandEvent& e);
    void OnItemSelected(wxTreeEvent& event);
    void OnShowPreview(wxCommandEvent& e);
    void OnGenerateCodeUI(wxUpdateUIEvent& e);
    void OnSaveProjectUI(wxUpdateUIEvent& e);
    void OnCancelPreviewUI(wxUpdateUIEvent& e);
    void OnShowPreviewUI(wxUpdateUIEvent& e);
    void OnCancelPreview(wxCommandEvent& e);
    void OnSizerForTopLevelWinUI(wxUpdateUIEvent& e);
    void OnItemRightClick(wxTreeEvent& event);
    void OnStyleChanged(wxPropertyGridEvent& event);
    void OnPropertyChanged(wxCommandEvent& e);
    void OnSizerTool(wxCommandEvent& e);
    void OnSetSizerProp1(wxCommandEvent& e);
    void OnSizerToolUI(wxUpdateUIEvent& e);
    void OnSetSizerProp1UI(wxUpdateUIEvent& e);
    void OnDelete(wxCommandEvent& e);
    void OnDeleteUI(wxUpdateUIEvent& e);
    void OnMoveItem(wxCommandEvent& e);
    void OnMoveItemUI(wxUpdateUIEvent& e);
    void OnMenuItemUI(wxUpdateUIEvent& e);
    void OnPreviewItemSelected(wxCommandEvent& e);
    void OnSelectToplevelItem(wxCommandEvent& e);
    void OnBookPageSelected(wxCommandEvent& e);
    void OnRibbonPageSelected(wxCommandEvent& e);
    void OnPreviewClosed(wxCommandEvent& e);
    void OnMenuItemClicked(wxCommandEvent& e);
    void OnCut(wxCommandEvent& e);
    void OnCopy(wxCommandEvent& e);
    void OnPaste(wxCommandEvent& e);
    void OnDuplicate(wxCommandEvent& e);
    void OnRename(wxCommandEvent& event);
    void OnUndo(wxCommandEvent& e);
    void OnRedo(wxCommandEvent& e);
    void OnRedoUI(wxUpdateUIEvent& e);
    void OnUndoUI(wxUpdateUIEvent& e);
    void OnLabelCurrentState(wxCommandEvent& e);
    void OnLoadCurrentState(wxCommandEvent& e);
    void OnBeginDrag(wxTreeEvent& event);
    void OnEndDrag(wxTreeEvent& event);
    void OnRefreshView(wxCommandEvent& e);
    void OnBarItemSelected(wxCommandEvent& e);
    void OnUpdatePreview(wxCommandEvent& e);
    void OnFindBar(clFindEvent& e);
};
