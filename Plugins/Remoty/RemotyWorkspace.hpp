#pragma once

#include "AsyncProcess/asyncprocess.h"
#include "FileSystemWorkspace/clFileSystemWorkspaceConfig.hpp"
#include "IWorkspace.h" // Base class: IWorkspace
#include "JSON.h"
#include "LSP/LSPEvent.h"
#include "clCodeLiteRemoteProcess.hpp"
#include "clFileSystemEvent.h"
#include "clRemoteFinderHelper.hpp"
#include "clRemoteTerminal.hpp"
#include "clSFTPEvent.h"
#include "clWorkspaceEvent.hpp"
#include "cl_command_event.h"
#include "ieditor.h"
#include "serialized_object.h"
#include "ssh/ssh_account_info.h"

#include <deque>
#include <functional>
#include <optional>
#include <unordered_map>
#include <wx/arrstr.h>
#include <wx/event.h>

#define WORKSPACE_TYPE_NAME "Remote over SSH"

class RemotyWorkspaceView;

struct LSPParams {
    wxString lsp_name;
    wxString command;
    std::vector<wxString> languages;
    size_t priority = 80;
    wxString working_directory;
    clEnvList_t env;

    void From(const JSONItem& json);
    bool IsOk() const;
};

class RemotyWorkspace : public IWorkspace
{
private:
    bool m_eventsConnected = false;
    RemotyWorkspaceView* m_view = nullptr;
    SSHAccountInfo m_account;
    wxString m_remoteWorkspaceFile;
    wxString m_localWorkspaceFile;
    wxString m_localUserWorkspaceFile;
    clFileSystemWorkspaceSettings m_settings;
    clCodeLiteRemoteProcess m_codeliteRemoteBuilder;
    clCodeLiteRemoteProcess m_codeliteRemoteFinder;
    long m_execPID = wxNOT_FOUND;
    clRemoteTerminal::ptr_t m_remote_terminal;
    wxArrayString m_workspaceFiles;
    clRemoteFinderHelper m_remoteFinder;
    bool m_buildInProgress = false;
    std::unordered_map<wxString, bool> m_old_servers_state;
    wxArrayString m_installedLSPs;
    wxString m_listLspOutput;
    wxStringSet_t m_replaceInFilesModifiedFiles;
    std::optional<int> m_indentWidth{std::nullopt};

    /// Session restore: the remote files that are still downloading (remote path -> the tab to restore)
    std::unordered_map<wxString, TabInfo> m_sessionPendingFiles;
    /// Session restore: the remote path of the tab to select once all the files are open
    wxString m_sessionActiveFile;
    /// Session restore: the workspace that we open once we are connected to its account
    wxString m_restoreAccount;
    wxString m_restoreWorkspace;
    /// Session restore: our connection request (see clSFTPManager::AsyncAddConnection), 0 if there is none
    std::optional<uint64_t> m_restoreRequestId{std::nullopt};

public:
    RemotyWorkspace();
    RemotyWorkspace(bool dummy);
    ~RemotyWorkspace() override;

    // IWorkspace
    wxString GetActiveProjectName() const override { return wxEmptyString; }
    wxString GetFileName() const override;
    wxString GetDir() const override;
    wxString GetFilesMask() const override;
    wxFileName GetProjectFileName(const wxString& projectName) const override;
    void GetProjectFiles(const wxString& projectName, wxArrayString& files) const override;
    wxString GetProjectFromFile(const wxFileName& filename) const override;
    void GetWorkspaceFiles(wxArrayString& files) const override;
    wxArrayString GetWorkspaceProjects() const override;
    bool IsBuildSupported() const override;
    bool IsProjectSupported() const override;
    wxString GetDebuggerName() const override;
    bool IsRemote() const override { return true; }
    wxString GetSshAccount() const override;

    bool CreateNew(wxString path, const wxString& name, const wxString& account);

    /**
     * @brief return the remote workspace directory (on the remote machine)
     */
    wxString GetRemoteWorkingDir() const;
    wxString GetName() const override;
    void SetProjectActive(const wxString& name) override;
    /**
     * @brief open workspace with at a given path (remote) and ssh account
     * @param path workspace file path (on the remote machine)
     * @param account ssh account defined in CodeLite
     */
    void OpenWorkspace(const wxString& path, const wxString& account);
    /**
     * @brief close the current workspace. Do nothing if there is no workspace opened
     */
    void CloseWorkspace();

    /**
     * @brief Attempt to open a remote file and open it in the editor
     */
    IEditor* OpenFile(const wxString& remote_file_path);

    /**
     * @brief attempt to load and edit codelite-remote.json file for this workspace
     */
    void OpenAndEditCodeLiteRemoteJson();

    // API
    bool IsOpened() const;
    const SSHAccountInfo& GetAccount() const { return m_account; }
    const wxString& GetLocalWorkspaceFile() const { return m_localWorkspaceFile; }
    const wxString& GetRemoteWorkspaceFile() const { return m_remoteWorkspaceFile; }
    const clFileSystemWorkspaceSettings& GetSettings() const { return m_settings; }
    clFileSystemWorkspaceSettings& GetSettings() { return m_settings; }
    void BuildTarget(const wxString& kind);

    /// Open a file, create if missing (configurable). Load the file into an editor
    IEditor* OpenFileInEditor(const wxString& filepath, bool createIfMissing = true) override;

    /**
     * @brief save the settings to the remote machine
     */
    void SaveSettings();
    /**
     * @brief refresh the workspace files list (by scanning them on the remote machine)
     */
    void ScanForWorkspaceFiles();

    /**
     * @brief perform find in files
     */
    void FindInFiles(const wxString& root_dir,
                     const wxString& file_extensions,
                     const wxString& exclude_patterns,
                     const wxString& find_what,
                     bool whole_word,
                     bool icase);
    /**
     * @brief perform replace in files
     */
    void ReplaceInFiles(const wxString& root_dir,
                        const wxString& file_extensions,
                        const wxString& exclude_patterns,
                        const wxString& find_what,
                        const wxString& replace_with,
                        bool whole_word,
                        bool icase);

    int GetIndentWidth() override;
    std::optional<IWorkspace::CommandResult> GetCommand(bool for_debug = false) const override;

protected:
    void BindEvents();
    void UnbindEvents();
    void Initialise();
    void OnOpenWorkspace(clCommandEvent& event);
    void OnReloadWorkspace(clCommandEvent& event);
    void OnCloseWorkspace(clCommandEvent& event);
    void DoClose(bool notify);
    /**
     * @brief restart the remote process. If it is already running and `restart` is set to false
     * do nothing. Otherwise, stop and start it again
     */
    void RestartCodeLiteRemote(clCodeLiteRemoteProcess* proc, const wxString& context, bool restart = false);
    void OnOpenResourceFile(clCommandEvent& event);
    void OnShutdown(clCommandEvent& event);
    void OnInitDone(wxCommandEvent& event);
    void OnLSPOpenFile(LSPEvent& event);
    void OnDownloadFile(clCommandEvent& event);
    void OnStopFindInFiles(clFindInFilesEvent& event);

    void OnSftpSaveError(clCommandEvent& event);
    void OnSftpSaveSuccess(clCommandEvent& event);
    void OnFrameTitle(clCommandEvent& event);
    void OnCreateNew(clWorkspaceEvent& event);

    /// codelite-remote exec handlers
    void DoProcessBuildOutput(const wxString& output, bool is_completed);

    /// open a workspace file
    void DoOpen(const wxString& path, const wxString& account);
    void OnCodeLiteRemoteTerminated(clCommandEvent& event);

    IProcess* DoRunSSHProcess(const wxString& scriptContent, bool sync = false);
    wxString GetTargetCommand(const wxString& target) const;
    void DoPrintBuildMessage(const wxString& message);
    void GetExecutable(wxString& exe, wxString& args, wxString& wd);

    void OnBuildStarting(clBuildEvent& event);
    void OnIsBuildInProgress(clBuildEvent& event);
    void OnStopBuild(clBuildEvent& event);
    void OnBuildHotspotClicked(clBuildEvent& event);
    void OnCustomTargetMenu(clContextMenuEvent& event);
    void OnNewWorkspace(clCommandEvent& event);
    void OnRun(clExecuteEvent& event);
    void OnStop(clExecuteEvent& event);
    void OnIsProgramRunning(clExecuteEvent& event);
    void OnExecProcessTerminated(clProcessEvent& event);
    void OnFindSwapped(clFileSystemEvent& event);
    void OnCodeLiteRemoteBuildOutput(clProcessEvent& event);
    void OnCodeLiteRemoteBuildOutputDone(clProcessEvent& event);

    // codelite-remote
    void OnCodeLiteRemoteFindProgress(clFindInFilesEvent& event);
    void OnCodeLiteRemoteFindDone(clFindInFilesEvent& event);

    void OnCodeLiteRemoteReplaceProgress(clFindInFilesEvent& event);
    void OnCodeLiteRemoteReplaceDone(clFindInFilesEvent& event);

    void OnCodeLiteRemoteListFilesProgress(clCommandEvent& event);
    void OnCodeLiteRemoteListFilesDone(clCommandEvent& event);

    wxString CreateEnvScriptContent() const;
    wxString UploadScript(const wxString& content, const wxString& script_path = wxEmptyString) const;

    /// Session: the name (a local path) that SessionManager uses to place the session file of a remote workspace
    static wxString MakeSessionName(const SSHAccountInfo& account, const wxString& remote_workspace_file);
    /// Session: the session name of the current workspace
    wxString GetSessionName() const;
    /// On startup: if the last session is of a remote workspace, open that workspace
    void OnRestoreSession(clCommandEvent& event);
    void OnRestoreConnected(clSFTPEvent& event);
    void OnRestoreConnectError(clSFTPEvent& event);
    /// Session: save the remote files that are open in the editors
    void SaveSession();
    void RestoreSession();
    /// Session restore: called when we do not wait for any file any more
    void DoSessionRestoreCompleted();
    void OnSaveSession(clCommandEvent& event);
    void OnSessionFileDownloaded(clSFTPEvent& event);
    void OnSessionFileDownloadError(clSFTPEvent& event);
    void SetFocusToActiveEditor();
};
