#pragma once

// main wxWidgets header file
#include "UI/import_dlg.h"
#include "UI/wxcTreeView.h"
#include "UI/wxguicraft_main_view.h"
#include "clFileSystemWatcher.h"
#include "gui.hpp"

#include <wx/fdrepdlg.h>
#include <wx/stc/stc.h>
#include <wx/wx.h>

class clCommandEvent;

class MainFrame : public MainFrameBase
{
protected:
    IManager* m_mgr = nullptr;
    GUICraftMainPanel* m_wxcView = nullptr;
    wxcTreeView* m_treeView = nullptr;
    wxFindReplaceDialog* m_findReplaceDialog = nullptr;
    wxFindReplaceData m_findData;
    bool m_frameRectApplied = false; // The saved geometry was applied when the frame was shown for the first time
    bool m_layoutRestored = false;   // The sash positions were restored (they are saved only after that)
    clFileSystemWatcher m_fileWatcher; // Watches the project file, only while the designer is visible
    wxString m_wxcpFile;               // The project file that the stamp below belongs to
    time_t m_wxcpModTime = 0;          // Modification time and size of the project file, as we last loaded / saved it
    size_t m_wxcpSize = 0;
    bool m_promptingReload = false; // A reload message box is open
    bool m_reloading = false;       // A reload was done, its "project loaded" event is not handled yet

protected:
    void OnFileOpen(wxCommandEvent& event) override;
    void OnBatchGenerateCode(wxCommandEvent& event) override;
    void OnBatchGenerateCodeUI(wxUpdateUIEvent& event) override;
    void OnFindUI(wxUpdateUIEvent& event) override;
    void OnOpenFindDialog(wxCommandEvent& event) override;
    void OnGenerateCodeUI(wxUpdateUIEvent& event) override;
    void OnGenerateCode(wxCommandEvent& event) override;
    void OnDeleteCustomControl(wxCommandEvent& event) override;
    void OnEditCustomControl(wxCommandEvent& event) override;
    void OnNewCustomControl(wxCommandEvent& event) override;
    virtual void OnOpen(wxCommandEvent& event);
    void OnOpenMenu(wxAuiToolBarEvent& event) override;
    void OnNewProject(wxCommandEvent& event) override;
    void OnOpenUI(wxUpdateUIEvent& event) override;
    void OnCloseUI(wxUpdateUIEvent& event) override;
    void OnSaveUI(wxUpdateUIEvent& event) override;
    void OnPasteUI(wxUpdateUIEvent& event) override;
    void OnSwitchToCodeliteUI(wxUpdateUIEvent& event) override;
    void OnSettings(wxCommandEvent& event) override;
    virtual void OnProjectClosed(wxCommandEvent& event);
    void OnHide(wxCommandEvent& event) override;
    void OnAbout(wxCommandEvent& event) override;
    void OnImportFB(wxCommandEvent& event) override;
    void OnImportSmith(wxCommandEvent& event) override;
    void OnImportXRC(wxCommandEvent& event) override;
    void OnRename(wxCommandEvent& event) override;
    void OnSwitchToCodelite(wxCommandEvent& event) override;
    void OnBuild(wxCommandEvent& event) override;
    void OnBuildUI(wxUpdateUIEvent& event) override;
    void OnCopy(wxCommandEvent& event) override;
    void OnCut(wxCommandEvent& event) override;
    void OnPaste(wxCommandEvent& event) override;
    void OnRedo(wxCommandEvent& event) override;
    void OnRedoUI(wxUpdateUIEvent& event) override;
    void OnSelectionUI(wxUpdateUIEvent& event) override;
    void OnUndo(wxCommandEvent& event) override;
    void OnUndoUI(wxUpdateUIEvent& event) override;
    void OnDeleteItem(wxCommandEvent& event) override;
    void OnDeleteItemUI(wxUpdateUIEvent& event) override;
    void OnPreview(wxCommandEvent& event) override;
    void OnPreviewUI(wxUpdateUIEvent& event) override;
    void OnClose(wxCommandEvent& event) override;
    void OnSave(wxCommandEvent& event) override;
    void OnReload(wxCommandEvent& event) override;
    void OnReloadUI(wxUpdateUIEvent& event) override;
    virtual void OnProjectModified(wxCommandEvent& e);
    virtual void OnProjectSynched(wxCommandEvent& e);
    virtual void OnProjectLoaded(wxCommandEvent& e);
    virtual void OnWorkspaceClosed(clWorkspaceEvent& e);
    virtual void OnCodeLiteGotFocus(wxCommandEvent& e);
    virtual void OnCodeEditorSelected(wxCommandEvent& e);
    void OnPageClosing(wxNotifyEvent& e);
    void OnProjectSaved(wxCommandEvent& e);
    void OnShowFrame(wxShowEvent& e);
    void OnIconizeFrame(wxIconizeEvent& e);
    void OnActivate(wxActivateEvent& e);
    void OnFileModified(clFileSystemEvent& e);
    void OnBitmapCodeGenerationCompleted(wxCommandEvent& e);

protected:
    wxTextCtrl* GetActiveTextCtrl();
    wxStyledTextCtrl* GetActiveSTC();
    bool DoFindText(wxStyledTextCtrl* stc, const wxFindReplaceData& frd, bool findNext);
    void DoOpenWxcpProject();
    /// Is the designer visible to the user? (shown, and not minimized)
    bool IsDesignerVisible() const;
    /// Watch the active project file while the designer is visible, otherwise stop watching
    void UpdateFileWatcher();
    /// Remember the current modification time and size of the project file
    void RememberProjectFileStamp();
    /// Load the current project file again from the disk (the caller asks the user first)
    void DoReloadProject();
    /// If the project file was modified outside the designer, suggest to reload it
    void CheckExternalModification();
    void DoCreateRecentMenu(wxMenu& menu, wxArrayString& history, std::shared_ptr<wxString> result);

    bool DoCreateVirtualFolder(const wxString& vdFullPath);
    void DoGenerateCode(const NewFormDetails& fd);
    void DoLoadAfterImport(ImportDlg::ImportFileData& data);
    bool DoReadFileContentAndPrompt(const wxFileName& fn, wxString& content, IEditor** editor);
    void DoUpdateDerivedClassEventHandlers(const wxString& className,
                                           const wxFileName& derivedSource,
                                           const wxFileName& derivedHeader);

public:
    MainFrame(wxWindow* parent, IManager* manager);
    ~MainFrame() override;
    void Retranslate() override;

    void AddForm(const NewFormDetails& fd) { m_treeView->AddForm(fd); }

    void LoadProject(const wxFileName& filename) { m_treeView->LoadProject(filename); }
    void SaveProject() { m_treeView->SaveProject(); }
    void CloseProject(bool saveBeforeClose) { m_treeView->CloseProject(saveBeforeClose); }

    IManager* GetManager() { return m_mgr; }
    GUICraftMainPanel* GetWxcView() { return m_wxcView; }

    void DisplayDesigner();
    void MinimizeDesigner();
    void HideDesigner();

    /// Set the position and the size of the frame (plugin mode): the saved ones, or - if there are none, or they are
    /// outside of the screen - the size of the parent (its height and 90% of its width), centered on it
    void ApplyFrameRect();
    /// Set the saved positions of the sashes of the 3 splitters. Called when the frame is shown, so the windows have
    /// their final size
    void RestoreLayout();
    /// Save the positions of the sashes, and - in plugin mode - the position and the size of the frame
    void SaveLayout();
    void OnGoingDown(clCommandEvent& event);

    void SetStatusMessage(const wxString& message);

    void OpenNewFormWizard(int type);

    void OpenDefineCustomControlWizard();
    void OpenEditCustomControlDialog();
    void OpenDeleteCustomControlDialog();

    void OpenXRCImporterDialog();
    void OpenWxFormBuilderImporterDialog(const wxString& filename);
    void OpenWxSmithImporterDialog(const wxString& filename);

    void OpenSettingsDialog();

    void OpenAboutDialog();

protected:
    // protected event handlers
    void OnCloseFrame(wxCloseEvent& event) override;

    DECLARE_EVENT_TABLE()
    void OnFindDlgClose(wxFindDialogEvent& event);
    void OnFindFirst(wxFindDialogEvent& event);
    void OnFindNext(wxFindDialogEvent& event);
};
