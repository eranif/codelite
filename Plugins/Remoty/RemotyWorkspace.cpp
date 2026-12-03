#include "RemotyWorkspace.hpp"

#include "AsyncProcess/asyncprocess.h"
#include "AsyncProcess/processreaderthread.h"
#include "Console/clConsoleBase.h"
#include "FileManager.hpp"
#include "FileSystemWorkspace/clFileSystemWorkspace.hpp"
#include "JSON.h"
#include "Platform/Platform.hpp"
#include "RemotyConfig.hpp"
#include "RemotyNewWorkspaceDlg.h"
#include "RemotySwitchToWorkspaceDlg.h"
#include "RemotyWorkspaceView.hpp"
#include "SFTPClientData.hpp"
#include "StringUtils.h"
#include "UnicodeSymbols.hpp"
#include "clCodeLiteRemoteProcess.hpp"
#include "clRemoteHost.hpp"
#include "clSFTPManager.hpp"
#include "clTempFile.hpp"
#include "clWorkspaceManager.h"
#include "clWorkspaceView.h"
#include "codelite_events.h"
#include "environmentconfig.h"
#include "event_notifier.h"
#include "file_logger.h"
#include "fileextmanager.h"
#include "fileutils.h"
#include "globals.h"
#include "imanager.h"
#include "macros.h"
#include "open_resource_dialog.h"
#include "sample_codelite_remote_json.cpp"
#include "sessionmanager.h"
#include "shell_command.h"
#include "wxCustomControls.hpp"

#include <wx/msgdlg.h>
#include <wx/stc/stc.h>
#include <wx/tokenzr.h>
#include <wx/uri.h>
#include <wx/utils.h>

#define CHECK_EVENT(e)     \
    {                      \
        if (!IsOpened()) { \
            e.Skip();      \
            return;        \
        }                  \
        event.Skip(false); \
    }

namespace
{
const char* CONTEXT_FINDER = "finder";
const char* CONTEXT_BUILDER = "builder";
constexpr int MAX_LOAD_WORKSPACE_RETRIES = 3;
} // namespace

RemotyWorkspace::RemotyWorkspace()
{
    SetWorkspaceType(WORKSPACE_TYPE_NAME);
    Initialise();
}

RemotyWorkspace::RemotyWorkspace(bool dummy)
{
    wxUnusedVar(dummy);
    SetWorkspaceType(WORKSPACE_TYPE_NAME);
}

RemotyWorkspace::~RemotyWorkspace() { UnbindEvents(); }

wxString RemotyWorkspace::GetFileName() const { return m_remoteWorkspaceFile; }
wxString RemotyWorkspace::GetDir() const { return GetFileName().BeforeLast('/'); }

wxString RemotyWorkspace::GetFilesMask() const { return clFileSystemWorkspace::Get().GetFilesMask(); }

wxFileName RemotyWorkspace::GetProjectFileName(const wxString& projectName) const
{
    wxUnusedVar(projectName);
    return wxFileName();
}

void RemotyWorkspace::GetProjectFiles(const wxString& projectName, wxArrayString& files) const
{
    wxUnusedVar(projectName);
    wxUnusedVar(files);
}

wxString RemotyWorkspace::GetProjectFromFile(const wxFileName& filename) const { return wxEmptyString; }

void RemotyWorkspace::GetWorkspaceFiles(wxArrayString& files) const
{
    files.clear();
    files.reserve(m_workspaceFiles.size());
    files.insert(files.end(), m_workspaceFiles.begin(), m_workspaceFiles.end());
}

wxArrayString RemotyWorkspace::GetWorkspaceProjects() const { return {}; }

bool RemotyWorkspace::IsBuildSupported() const { return true; }

bool RemotyWorkspace::IsProjectSupported() const { return false; }

void RemotyWorkspace::BindEvents()
{
    if (m_eventsConnected) {
        return;
    }

    EventNotifier::Get()->Bind(wxEVT_SWITCHING_TO_WORKSPACE, &RemotyWorkspace::OnOpenWorkspace, this);
    EventNotifier::Get()->Bind(wxEVT_CMD_RELOAD_WORKSPACE, &RemotyWorkspace::OnReloadWorkspace, this);
    EventNotifier::Get()->Bind(wxEVT_CMD_CLOSE_WORKSPACE, &RemotyWorkspace::OnCloseWorkspace, this);
    EventNotifier::Get()->Bind(wxEVT_BUILD_STARTING, &RemotyWorkspace::OnBuildStarting, this);
    EventNotifier::Get()->Bind(wxEVT_GET_IS_BUILD_IN_PROGRESS, &RemotyWorkspace::OnIsBuildInProgress, this);
    EventNotifier::Get()->Bind(wxEVT_STOP_BUILD, &RemotyWorkspace::OnStopBuild, this);
    EventNotifier::Get()->Bind(wxEVT_BUILD_CUSTOM_TARGETS_MENU_SHOWING, &RemotyWorkspace::OnCustomTargetMenu, this);
    EventNotifier::Get()->Bind(wxEVT_BUILD_OUTPUT_HOTSPOT_CLICKED, &RemotyWorkspace::OnBuildHotspotClicked, this);
    EventNotifier::Get()->Bind(wxEVT_CMD_CREATE_NEW_WORKSPACE, &RemotyWorkspace::OnNewWorkspace, this);
    EventNotifier::Get()->Bind(wxEVT_CMD_EXECUTE_ACTIVE_PROJECT, &RemotyWorkspace::OnRun, this);
    EventNotifier::Get()->Bind(wxEVT_CMD_STOP_EXECUTED_PROGRAM, &RemotyWorkspace::OnStop, this);
    EventNotifier::Get()->Bind(wxEVT_CMD_IS_PROGRAM_RUNNING, &RemotyWorkspace::OnIsProgramRunning, this);
    EventNotifier::Get()->Bind(wxEVT_FILE_FIND_MATCHING_PAIR, &RemotyWorkspace::OnFindSwapped, this);
    Bind(wxEVT_TERMINAL_EXIT, &RemotyWorkspace::OnExecProcessTerminated, this);
    EventNotifier::Get()->Bind(wxEVT_OPEN_RESOURCE_FILE_SELECTED, &RemotyWorkspace::OnOpenResourceFile, this);
    EventNotifier::Get()->Bind(wxEVT_GOING_DOWN, &RemotyWorkspace::OnShutdown, this);
    EventNotifier::Get()->Bind(wxEVT_INIT_DONE, &RemotyWorkspace::OnInitDone, this);
    EventNotifier::Get()->Bind(wxEVT_LSP_OPEN_FILE, &RemotyWorkspace::OnLSPOpenFile, this);
    EventNotifier::Get()->Bind(wxEVT_DOWNLOAD_FILE, &RemotyWorkspace::OnDownloadFile, this);
    EventNotifier::Get()->Bind(wxEVT_FINDINFILES_STOP_SEARCH, &RemotyWorkspace::OnStopFindInFiles, this);

    EventNotifier::Get()->Bind(wxEVT_SFTP_ASYNC_SAVE_COMPLETED, &RemotyWorkspace::OnSftpSaveSuccess, this);
    EventNotifier::Get()->Bind(wxEVT_SFTP_ASYNC_SAVE_ERROR, &RemotyWorkspace::OnSftpSaveError, this);
    EventNotifier::Get()->Bind(wxEVT_SAVE_SESSION_NEEDED, &RemotyWorkspace::OnSaveSession, this);
    EventNotifier::Get()->Bind(wxEVT_RESTORE_SESSION_NEEDED, &RemotyWorkspace::OnRestoreSession, this);
    EventNotifier::Get()->Bind(wxEVT_SFTP_CONNECTED, &RemotyWorkspace::OnRestoreConnected, this);
    EventNotifier::Get()->Bind(wxEVT_SFTP_CONNECT_ERROR, &RemotyWorkspace::OnRestoreConnectError, this);
    EventNotifier::Get()->Bind(wxEVT_SFTP_FILE_DOWNLOADED, &RemotyWorkspace::OnSessionFileDownloaded, this);
    EventNotifier::Get()->Bind(wxEVT_SFTP_FILE_DOWNLOAD_ERROR, &RemotyWorkspace::OnSessionFileDownloadError, this);
    EventNotifier::Get()->Bind(wxEVT_CL_FRAME_TITLE, &RemotyWorkspace::OnFrameTitle, this);
    EventNotifier::Get()->Bind(wxEVT_WORKSPACE_CREATE_NEW, &RemotyWorkspace::OnCreateNew, this);

    // codelite-remote events

    // finder
    m_codeliteRemoteFinder.Bind(wxEVT_CODELITE_REMOTE_RESTARTED, &RemotyWorkspace::OnCodeLiteRemoteTerminated, this);
    m_codeliteRemoteFinder.Bind(
        wxEVT_CODELITE_REMOTE_FIND_RESULTS, &RemotyWorkspace::OnCodeLiteRemoteFindProgress, this);
    m_codeliteRemoteFinder.Bind(
        wxEVT_CODELITE_REMOTE_FIND_RESULTS_DONE, &RemotyWorkspace::OnCodeLiteRemoteFindDone, this);
    m_codeliteRemoteFinder.Bind(
        wxEVT_CODELITE_REMOTE_REPLACE_DONE, &RemotyWorkspace::OnCodeLiteRemoteReplaceDone, this);
    m_codeliteRemoteFinder.Bind(
        wxEVT_CODELITE_REMOTE_REPLACE_RESULTS, &RemotyWorkspace::OnCodeLiteRemoteReplaceProgress, this);
    m_codeliteRemoteFinder.Bind(
        wxEVT_CODELITE_REMOTE_LIST_FILES, &RemotyWorkspace::OnCodeLiteRemoteListFilesProgress, this);
    m_codeliteRemoteFinder.Bind(
        wxEVT_CODELITE_REMOTE_LIST_FILES_DONE, &RemotyWorkspace::OnCodeLiteRemoteListFilesDone, this);

    // builder
    m_codeliteRemoteBuilder.Bind(
        wxEVT_CODELITE_REMOTE_EXEC_OUTPUT, &RemotyWorkspace::OnCodeLiteRemoteBuildOutput, this);
    m_codeliteRemoteBuilder.Bind(
        wxEVT_CODELITE_REMOTE_EXEC_DONE, &RemotyWorkspace::OnCodeLiteRemoteBuildOutputDone, this);
    m_codeliteRemoteBuilder.Bind(wxEVT_CODELITE_REMOTE_RESTARTED, &RemotyWorkspace::OnCodeLiteRemoteTerminated, this);
}

void RemotyWorkspace::UnbindEvents()
{
    if (!m_eventsConnected) {
        return;
    }
    EventNotifier::Get()->Unbind(wxEVT_SWITCHING_TO_WORKSPACE, &RemotyWorkspace::OnOpenWorkspace, this);
    EventNotifier::Get()->Unbind(wxEVT_CMD_CLOSE_WORKSPACE, &RemotyWorkspace::OnCloseWorkspace, this);
    EventNotifier::Get()->Unbind(wxEVT_CMD_RELOAD_WORKSPACE, &RemotyWorkspace::OnReloadWorkspace, this);
    EventNotifier::Get()->Unbind(wxEVT_BUILD_STARTING, &RemotyWorkspace::OnBuildStarting, this);
    EventNotifier::Get()->Unbind(wxEVT_GET_IS_BUILD_IN_PROGRESS, &RemotyWorkspace::OnIsBuildInProgress, this);
    EventNotifier::Get()->Unbind(wxEVT_BUILD_OUTPUT_HOTSPOT_CLICKED, &RemotyWorkspace::OnBuildHotspotClicked, this);
    EventNotifier::Get()->Unbind(wxEVT_CMD_CREATE_NEW_WORKSPACE, &RemotyWorkspace::OnNewWorkspace, this);
    EventNotifier::Get()->Unbind(wxEVT_CMD_EXECUTE_ACTIVE_PROJECT, &RemotyWorkspace::OnRun, this);
    EventNotifier::Get()->Unbind(wxEVT_CMD_STOP_EXECUTED_PROGRAM, &RemotyWorkspace::OnStop, this);
    EventNotifier::Get()->Unbind(wxEVT_FILE_FIND_MATCHING_PAIR, &RemotyWorkspace::OnFindSwapped, this);
    EventNotifier::Get()->Unbind(wxEVT_SFTP_ASYNC_SAVE_COMPLETED, &RemotyWorkspace::OnSftpSaveSuccess, this);
    EventNotifier::Get()->Unbind(wxEVT_SFTP_ASYNC_SAVE_ERROR, &RemotyWorkspace::OnSftpSaveError, this);
    EventNotifier::Get()->Unbind(wxEVT_SAVE_SESSION_NEEDED, &RemotyWorkspace::OnSaveSession, this);
    EventNotifier::Get()->Unbind(wxEVT_RESTORE_SESSION_NEEDED, &RemotyWorkspace::OnRestoreSession, this);
    EventNotifier::Get()->Unbind(wxEVT_SFTP_CONNECTED, &RemotyWorkspace::OnRestoreConnected, this);
    EventNotifier::Get()->Unbind(wxEVT_SFTP_CONNECT_ERROR, &RemotyWorkspace::OnRestoreConnectError, this);
    EventNotifier::Get()->Unbind(wxEVT_SFTP_FILE_DOWNLOADED, &RemotyWorkspace::OnSessionFileDownloaded, this);
    EventNotifier::Get()->Unbind(wxEVT_SFTP_FILE_DOWNLOAD_ERROR, &RemotyWorkspace::OnSessionFileDownloadError, this);

    Unbind(wxEVT_TERMINAL_EXIT, &RemotyWorkspace::OnExecProcessTerminated, this);
    EventNotifier::Get()->Unbind(wxEVT_OPEN_RESOURCE_FILE_SELECTED, &RemotyWorkspace::OnOpenResourceFile, this);
    EventNotifier::Get()->Unbind(wxEVT_GOING_DOWN, &RemotyWorkspace::OnShutdown, this);
    EventNotifier::Get()->Unbind(wxEVT_INIT_DONE, &RemotyWorkspace::OnInitDone, this);
    EventNotifier::Get()->Unbind(wxEVT_LSP_OPEN_FILE, &RemotyWorkspace::OnLSPOpenFile, this);
    EventNotifier::Get()->Unbind(wxEVT_DOWNLOAD_FILE, &RemotyWorkspace::OnDownloadFile, this);
    EventNotifier::Get()->Unbind(wxEVT_FINDINFILES_STOP_SEARCH, &RemotyWorkspace::OnStopFindInFiles, this);
    EventNotifier::Get()->Unbind(wxEVT_WORKSPACE_CREATE_NEW, &RemotyWorkspace::OnCreateNew, this);

    // codelite-remote events

    // finder
    m_codeliteRemoteFinder.Unbind(
        wxEVT_CODELITE_REMOTE_FIND_RESULTS, &RemotyWorkspace::OnCodeLiteRemoteFindProgress, this);
    m_codeliteRemoteFinder.Unbind(
        wxEVT_CODELITE_REMOTE_FIND_RESULTS_DONE, &RemotyWorkspace::OnCodeLiteRemoteFindDone, this);
    m_codeliteRemoteFinder.Unbind(wxEVT_CODELITE_REMOTE_RESTARTED, &RemotyWorkspace::OnCodeLiteRemoteTerminated, this);
    m_codeliteRemoteFinder.Unbind(
        wxEVT_CODELITE_REMOTE_LIST_FILES, &RemotyWorkspace::OnCodeLiteRemoteListFilesProgress, this);
    m_codeliteRemoteFinder.Unbind(
        wxEVT_CODELITE_REMOTE_LIST_FILES_DONE, &RemotyWorkspace::OnCodeLiteRemoteListFilesDone, this);

    // builder
    m_codeliteRemoteBuilder.Unbind(
        wxEVT_CODELITE_REMOTE_EXEC_OUTPUT, &RemotyWorkspace::OnCodeLiteRemoteBuildOutput, this);
    m_codeliteRemoteBuilder.Unbind(
        wxEVT_CODELITE_REMOTE_EXEC_DONE, &RemotyWorkspace::OnCodeLiteRemoteBuildOutputDone, this);
    m_codeliteRemoteBuilder.Unbind(wxEVT_CODELITE_REMOTE_RESTARTED, &RemotyWorkspace::OnCodeLiteRemoteTerminated, this);
    m_eventsConnected = false;
}

void RemotyWorkspace::OnCodeLiteRemoteTerminated(clCommandEvent& event)
{
    if (event.GetEventObject() == &m_codeliteRemoteBuilder) {
        clWARNING() << "codelite-remote (builder) terminated" << endl;
        m_buildInProgress = false;
    }
}

void RemotyWorkspace::OnOpenWorkspace(clCommandEvent& event)
{
    RemotySwitchToWorkspaceDlg dlg(EventNotifier::Get()->TopFrame());
    if (dlg.ShowModal() != wxID_OK) {
        return;
    }

    if (!dlg.IsRemote()) {
        event.Skip();
        event.SetFileName(dlg.GetPath());

    } else {
        DoOpen(dlg.GetPath(), dlg.GetAccount());
    }
}

void RemotyWorkspace::OnCloseWorkspace(clCommandEvent& event)
{
    event.Skip();
    // we don't fire the `XRCID("close_workspace")` event here
    // since this is how we got here in the first place
    DoClose(true);
    m_indentWidth = std::nullopt;
}

void RemotyWorkspace::Initialise()
{
    if (m_eventsConnected) {
        return;
    }
    BindEvents();
    m_view = new RemotyWorkspaceView(clGetManager()->GetWorkspaceView()->GetBook(), this);
    clGetManager()->GetWorkspaceView()->AddPage(m_view, WORKSPACE_TYPE_NAME);
}

bool RemotyWorkspace::IsOpened() const { return !m_account.GetAccountName().empty(); }

void RemotyWorkspace::DoClose(bool notify)
{
    m_listLspOutput.clear();
    if (!IsOpened()) {
        clDEBUG() << "Remoty: DoClose() -> not opened..." << endl;
        return;
    }

    // Store the open files, before we close them. When CodeLite exits (notify is false), the editors are already
    // closed: the session was saved earlier, in OnSaveSession()
    if (notify) {
        SaveSession();
    }
    m_sessionPendingFiles.clear();
    m_sessionActiveFile.clear();

    m_view->CloseWorkspace();
    m_settings.Save(m_localWorkspaceFile, m_localUserWorkspaceFile);
    m_settings.Clear();

    m_account = {};
    m_remoteWorkspaceFile.clear();
    m_localWorkspaceFile.clear();
    m_localUserWorkspaceFile.clear();
    m_replaceInFilesModifiedFiles.clear();

    m_codeliteRemoteBuilder.Stop();
    m_codeliteRemoteFinder.Stop();

    if (notify) {
        // notify CodeLite to close all opened files
        wxCommandEvent eventClose(wxEVT_MENU, wxID_CLOSE_ALL);
        eventClose.SetEventObject(EventNotifier::Get()->TopFrame());
        EventNotifier::Get()->TopFrame()->GetEventHandler()->ProcessEvent(eventClose);

        // Notify workspace closed event
        clWorkspaceEvent event_closed(wxEVT_WORKSPACE_CLOSED);
        EventNotifier::Get()->ProcessEvent(event_closed);
    }
}

void RemotyWorkspace::SaveSettings()
{
    if (m_remoteWorkspaceFile.empty() || m_localWorkspaceFile.empty() || m_account.GetAccountName().empty()) {
        return;
    }

    wxBusyCursor bc;
    m_settings.Save(m_localWorkspaceFile, m_localUserWorkspaceFile);
    clSFTPManager::Get().AsyncSaveFile(m_localWorkspaceFile, m_remoteWorkspaceFile, m_account.GetAccountName());
}

void RemotyWorkspace::OnBuildStarting(clBuildEvent& event)
{
    event.Skip();
    if (IsOpened()) {
        event.Skip(false);
        // before we start the build, save all modified files
        clGetManager()->SaveAll(false);
        BuildTarget(event.GetKind());
    }
}

wxString RemotyWorkspace::GetTargetCommand(const wxString& target) const
{
    if (!m_settings.GetSelectedConfig()) {
        return wxEmptyString;
    }
    const auto& M = m_settings.GetSelectedConfig()->GetBuildTargets();
    if (M.count(target)) {
        wxString cmd = M.find(target)->second;
        return cmd;
    }
    return wxEmptyString;
}

void RemotyWorkspace::BuildTarget(const wxString& target)
{
    wxBusyCursor bc;
    auto conf = m_settings.GetSelectedConfig();
    if (!conf) {
        ::clMessageBox(_("You should have at least one workspace configuration.\n0 found\nOpen the project "
                         "settings and add one"),
                       "CodeLite",
                       wxICON_ERROR | wxCENTER);
        return;
    }

    wxString cmd = GetTargetCommand(target);
    if (cmd.empty()) {
        ::clMessageBox(_("Don't know how to run '") + target + "'", "CodeLite", wxICON_ERROR | wxCENTER);
        return;
    }

    auto envlist = FileUtils::CreateEnvironment(conf->GetEnvironment());
    wxString working_dir = GetRemoteWorkingDir();
    m_codeliteRemoteBuilder.Exec(cmd, working_dir, envlist);
    m_buildInProgress = true;

    // notify about starting build process.
    // we pass the selected compiler in the event
    clBuildEvent e(wxEVT_BUILD_PROCESS_STARTED);
    e.SetToolchain(conf->GetCompiler());
    EventNotifier::Get()->ProcessEvent(e);

    // Notify about build process started
    clBuildEvent eventStart(wxEVT_BUILD_STARTED);
    EventNotifier::Get()->ProcessEvent(eventStart);
}

void RemotyWorkspace::DoPrintBuildMessage(const wxString& message)
{
    clBuildEvent e(wxEVT_BUILD_PROCESS_ADDLINE);
    e.SetString(message);
    EventNotifier::Get()->ProcessEvent(e);
}

void RemotyWorkspace::OnIsBuildInProgress(clBuildEvent& event)
{
    CHECK_EVENT(event);
    event.SetIsRunning(m_codeliteRemoteBuilder.IsRunning() && m_buildInProgress);
}

void RemotyWorkspace::OnStopBuild(clBuildEvent& event)
{
    CHECK_EVENT(event);
    RestartCodeLiteRemote(&m_codeliteRemoteBuilder, m_codeliteRemoteBuilder.GetContext(), true);
    m_buildInProgress = false;

    clBuildEvent eventStopped(wxEVT_BUILD_ENDED);
    EventNotifier::Get()->AddPendingEvent(eventStopped);
}

void RemotyWorkspace::OnCustomTargetMenu(clContextMenuEvent& event)
{
    CHECK_EVENT(event);
    CHECK_PTR_RET(m_settings.GetSelectedConfig());

    wxMenu* menu = event.GetMenu();
    wxArrayString arrTargets;
    const auto& targets = m_settings.GetSelectedConfig()->GetBuildTargets();

    std::unordered_map<int, wxString> M;
    for (const auto& vt : targets) {
        const wxString& name = vt.first;
        int menuId = wxXmlResource::GetXRCID(vt.first);
        M.insert({menuId, name});
        menu->Append(menuId, name, name, wxITEM_NORMAL);
        menu->Bind(
            wxEVT_MENU,
            [=, this](wxCommandEvent& e) {
                auto iter = M.find(e.GetId());
                if (iter == M.end()) {
                    return;
                }
                this->CallAfter(&RemotyWorkspace::BuildTarget, iter->second);
            },
            menuId);
    }
}

void RemotyWorkspace::OnBuildHotspotClicked(clBuildEvent& event)
{
    CHECK_EVENT(event);
    wxString filename = event.GetFileName();
    int line_number = event.GetLineNumber();
    wxString basepath = event.GetBuildDir();

    clDEBUG() << "Remoty: attempting to open file:" << filename << endl;
    clDEBUG() << "Remoty: build directory:" << basepath << endl;

    wxFileName fn(filename);
    if (fn.IsRelative(wxPATH_UNIX)) {
        // attempt to make it absolute
        basepath = basepath.empty() ? GetRemoteWorkingDir() : basepath;
        fn.MakeAbsolute(basepath, wxPATH_UNIX);
        filename = fn.GetFullPath(wxPATH_UNIX);
        LOG_IF_DEBUG
        {
            clDEBUG() << "Remoty: using basepath:" << basepath << endl;
            clDEBUG() << "Remoty: file is relative, converting to fullpath:" << filename << endl;
        }
    }

    // download the file
    wxBusyCursor bc;
    clGetManager()->GetStatusBar()->SetStatusText(_("Downloading file: ") + filename);
    auto editor = clSFTPManager::Get().OpenFile(filename, m_account.GetAccountName());
    if (editor) {
        // the compiler report line numbers from 1
        // clEditor start counting lines from 0
        // hence the -1
        editor->CenterLine(line_number - 1);
        CallAfter(&RemotyWorkspace::SetFocusToActiveEditor);
    }
}

void RemotyWorkspace::SetFocusToActiveEditor()
{
    auto editor = clGetManager()->GetActiveEditor();
    CHECK_PTR_RET(editor);

    editor->SetActive();
}

bool RemotyWorkspace::CreateNew(wxString path, const wxString& name, const wxString& account)
{
    // Create the file
    clTempFile tmpfile;
    clFileSystemWorkspaceSettings s;
    s.Save(tmpfile.GetFileName());

    wxString dir = path;
    path << "/" << name << ".workspace";
    // upload this file to the remote location
    clDEBUG() << "Writing file: [" << account << "]" << tmpfile.GetFullPath() << "->" << path << endl;
    auto acc = SSHAccountInfo::LoadAccount(account);
    if (!clSFTPManager::Get().NewFolder(dir, acc)) {
        ::clMessageBox(
            wxString() << _("Failed to create new workspace directory:\n") << dir, "CodeLite", wxOK | wxICON_ERROR);
        return false;
    }

    if (!clSFTPManager::Get().AwaitSaveFile(tmpfile.GetFullPath(), path, account)) {
        ::clMessageBox(
            wxString() << _("Failed to create new workspace file:\n") << path, "CodeLite", wxOK | wxICON_ERROR);
        return false;
    }

    // Create .codelite/codelite-remote.json file with default settings.
    wxString codelite_remote_json;
    codelite_remote_json << dir << "/.codelite/codelite-remote.json";

    if (clSFTPManager::Get().NewFolder(dir + "/.codelite", acc)) {
        if (!clSFTPManager::Get().AwaitWriteFile(DEFAULT_CODELITE_REMOTE_JSON, codelite_remote_json, account)) {
            clWARNING() << "Failed to write file:" << codelite_remote_json << endl;
        }
    } else {
        clWARNING() << "Failed to create directory:" << dir << "/.codelite" << endl;
    }

    // add this file to the list of recently opened workspaces
    RemotyConfig config;
    RemoteWorkspaceInfo wi{account, path};
    config.UpdateRecentWorkspaces(wi);
    DoOpen(path, account);
    return true;
}

void RemotyWorkspace::OnNewWorkspace(clCommandEvent& event)
{
    event.Skip();
    if (event.GetString() == GetWorkspaceType()) {
        event.Skip(false);
        // Prompt the user for folder and name
        RemotyNewWorkspaceDlg dlg(EventNotifier::Get()->TopFrame());
        if (dlg.ShowModal() != wxID_OK) {
            return;
        }

        // create the workspace file
        wxString name;
        wxString path;
        wxString account;
        dlg.GetData(name, path, account);
        CreateNew(path, name, account);
    }
}

void RemotyWorkspace::DoOpen(const wxString& file_path, const wxString& account)
{
    // Close any opened workspace
    CloseWorkspace();

    // Load the account
    auto ssh_account = SSHAccountInfo::LoadAccount(account);

    if (ssh_account.GetAccountName().empty()) {
        ::clMessageBox(
            _("Could not find a matching SSH account to load the workspace!"), "CodeLite", wxICON_ERROR | wxCENTER);
        return;
    }

    wxBusyCursor bc;
    wxFileName localFile;
    for (size_t i = 0; i < MAX_LOAD_WORKSPACE_RETRIES; ++i) {
        // first: attempt to download the workspace file and store it locally
        localFile = clSFTPManager::Get().Download(file_path, account);
        if (localFile.IsOk()) {
            break;
        }

        // check if we can do another retry
        if ((i + 1) >= MAX_LOAD_WORKSPACE_RETRIES) {
            // retries exhausted
            ::clMessageBox(_("Failed to download remote workspace file!\n") + clSFTPManager::Get().GetLastError(),
                           "CodeLite",
                           wxICON_ERROR | wxCENTER);
            return;
        }
        clGetManager()->SetStatusMessage(_("Retrying to load workspace..."));
    }

    wxFileName userSettings{clStandardPaths::Get().GetUserDataDir(), localFile.GetFullName()};
    userSettings.AppendDir("Remoty");
    userSettings.AppendDir("LocalWorkspaces");
    userSettings.Mkdir(wxPATH_MKDIR_FULL);
    clDEBUG() << "User workspace file is set:" << userSettings << endl;
    if (!m_settings.Load(localFile, userSettings)) {
        ::clMessageBox(
            _("Failed to load workspace file: ") + m_localWorkspaceFile, "CodeLite", wxICON_ERROR | wxCENTER);
        return;
    }

    m_account = ssh_account;
    m_remoteWorkspaceFile = file_path;
    m_localWorkspaceFile = localFile.GetFullPath();
    m_localUserWorkspaceFile = userSettings.GetFullPath();

    wxString fixed_path = file_path;
    fixed_path.Replace("\\", "/");
    wxString workspacePath = GetRemoteWorkingDir();
    if (workspacePath.empty()) {
        ::clMessageBox(_("Invalid empty remote path provided"), "CodeLite", wxICON_ERROR | wxCENTER);
        return;
    }
    m_view->OpenWorkspace(workspacePath, m_account.GetAccountName());

    // Notify CodeLite that this workspace is opened
    clGetManager()->GetWorkspaceView()->SelectPage(GetWorkspaceType());
    clWorkspaceManager::Get().SetWorkspace(this);

    // wrap the command in ssh
    EnvSetter setter;
    const auto ssh_exe = ThePlatform->Which("ssh");
    if (!ssh_exe) {
        ::clMessageBox(
            _("Could not locate ssh executable in your PATH!\nUpdate your PATH from 'settings -> environment "
              "variables' to a location that contains your 'ssh' executable"),
            "CodeLite",
            wxICON_ERROR | wxOK | wxCENTER);
    }

    RestartCodeLiteRemote(&m_codeliteRemoteBuilder, CONTEXT_BUILDER);
    RestartCodeLiteRemote(&m_codeliteRemoteFinder, CONTEXT_FINDER);
    ScanForWorkspaceFiles();

    // Notify that the a new workspace is loaded
    clWorkspaceEvent open_event(wxEVT_WORKSPACE_LOADED);
    open_event.SetIsRemote(true);
    open_event.SetFileName(m_remoteWorkspaceFile);
    open_event.SetString(m_remoteWorkspaceFile);
    open_event.SetRemoteAccount(m_account.GetAccountName());
    open_event.SetWorkspaceType(GetWorkspaceType());

    // we need this to be processed first
    clRemoteHost::Instance()->ProcessEvent(open_event);

    // Fire the `wxEVT_WORKSPACE_LOADED` event
    EventNotifier::Get()->ProcessEvent(open_event);

    // update the remote workspace list
    RemotyConfig config;
    RemoteWorkspaceInfo wi{m_account.GetAccountName(), m_remoteWorkspaceFile};
    config.UpdateRecentWorkspaces(wi);

    CallAfter(&RemotyWorkspace::RestoreSession);
}

void RemotyWorkspace::GetExecutable(wxString& exe, wxString& args, wxString& wd)
{
    auto conf = m_settings.GetSelectedConfig();
    CHECK_PTR_RET(conf);

    exe = conf->GetExecutable();
    args = conf->GetArgs();
    wd = conf->GetWorkingDirectory().IsEmpty() ? GetDir() : conf->GetWorkingDirectory();
}

IProcess* RemotyWorkspace::DoRunSSHProcess(const wxString& scriptContent, bool sync)
{
    wxString path = UploadScript(scriptContent);
    std::vector<wxString> args = {"/bin/bash", path};
    size_t flags = IProcessCreateDefault | IProcessCreateSSH;
    if (sync) {
        flags |= IProcessCreateSync;
    }
    return ::CreateAsyncProcess(this, args, flags, wxEmptyString, nullptr, m_account.GetAccountName());
}

wxString RemotyWorkspace::GetRemoteWorkingDir() const { return m_remoteWorkspaceFile.BeforeLast('/'); }

void RemotyWorkspace::OnRun(clExecuteEvent& event)
{
    CHECK_EVENT(event);
    auto conf = m_settings.GetSelectedConfig();
    CHECK_PTR_RET(conf);

    wxString command;
    command = conf->GetExecutable();
    if (command.empty()) {
        ::clMessageBox(_("Please specify an executable to run"), "CodeLite", wxICON_ERROR | wxOK | wxOK_DEFAULT);
        return;
    }

    // the main command to run
    StringUtils::WrapWithQuotes(command);

    wxString args = conf->GetArgs();
    args.Replace("\r", wxEmptyString);
    args.Replace("\n", " ");
    auto args_arr = StringUtils::BuildArgv(args);

    // append the args
    for (auto& arg : args_arr) {
        arg.Trim().Trim(false);
        // wrap with quotes if required
        StringUtils::WrapWithQuotes(arg);
        command << " " << arg;
    }

    wxString envString = CreateEnvScriptContent();
    wxString wd = conf->GetWorkingDirectory();
    wd.Trim().Trim(false);

    if (wd.empty()) {
        wd = GetRemoteWorkingDir();
    }

    wxString scriptContent;
    scriptContent << envString << "\n";
    scriptContent << "cd " << wd << "\n";

    command.Trim().Trim(false);
    scriptContent << command << "\n";
    scriptContent << "exit $?";

    wxString script_path = UploadScript(scriptContent);

    // build the command
    wxString cmd_args;
    cmd_args << m_account.GetUsername() << "@" << m_account.GetHost() << " -p " << m_account.GetPort() << " '";
    cmd_args << "/bin/bash " << script_path << "'";

    // start the process
    auto terminal = clConsoleBase::GetTerminal();
    terminal->SetCommand("ssh", cmd_args);
    terminal->SetTerminalNeeded(true);
    terminal->SetWaitWhenDone(true);
    terminal->SetSink(this);
    terminal->Start();
    m_execPID = terminal->GetPid();
}

void RemotyWorkspace::OnStop(clExecuteEvent& event)
{
    CHECK_EVENT(event);
    if (m_execPID != wxNOT_FOUND) {
        ::clKill(m_execPID, wxSIGTERM, true, false);
        m_execPID = wxNOT_FOUND;
    }
}

wxString RemotyWorkspace::CreateEnvScriptContent() const
{
    auto conf = m_settings.GetSelectedConfig();
    CHECK_PTR_RET_EMPTY_STRING(conf);

    const wxString& envstr = conf->GetEnvironment();
    auto envmap = FileUtils::CreateEnvironment(envstr);

    wxString content;
    content << "# prepare the environment variables\n";
    for (auto& vt : envmap) {
        content << "export " << vt.first << "=" << StringUtils::WrapWithQuotes(vt.second) << "\n";
    }
    return content;
}

wxString RemotyWorkspace::UploadScript(const wxString& content, const wxString& script_path) const
{
    wxString script_content;
    script_content << "#!/bin/bash -e\n"; // stop at first error
    script_content << content;

    wxString default_path;
    default_path << "/tmp/codelite-remoty." << clGetUserName() << ".sh";

    wxString path = default_path;
    if (!script_path.empty()) {
        path = script_path;
    }

    if (!clSFTPManager::Get().AwaitWriteFile(script_content, path, m_account.GetAccountName())) {
        ::clMessageBox(_("Failed to write remote script on the remote machine!"), "CodeLite", wxICON_ERROR | wxCENTER);
        return wxEmptyString;
    }
    return path;
}

void RemotyWorkspace::OnIsProgramRunning(clExecuteEvent& event)
{
    CHECK_EVENT(event);
    event.SetAnswer(m_execPID != wxNOT_FOUND);
}

void RemotyWorkspace::OnExecProcessTerminated(clProcessEvent& event)
{
    wxUnusedVar(event);
    m_execPID = wxNOT_FOUND;
}

void RemotyWorkspace::OnFindSwapped(clFileSystemEvent& event)
{
    auto editor = clGetManager()->GetActiveEditor();
    if (!editor) {
        event.Skip();
        return;
    }
    if (!editor->IsRemoteFile()) {
        event.Skip();
        return;
    }
    CHECK_EVENT(event);
    std::vector<wxString> exts;

    // replace the file extension
    auto type = FileExtManager::GetTypeFromExtension(editor->GetFileName().GetFullName());
    if (type == FileExtManager::TypeSourceC || type == FileExtManager::TypeSourceCpp) {
        // try to find a header file
        exts.push_back("h");
        exts.push_back("hpp");
        exts.push_back("hxx");
        exts.push_back("h++");

    } else {
        // try to find a implementation file
        exts.push_back("cpp");
        exts.push_back("cxx");
        exts.push_back("cc");
        exts.push_back("c++");
        exts.push_back("c");
    }

    wxString remote_path = editor->GetRemotePath();
    for (const auto& other_ext : exts) {
        remote_path = remote_path.BeforeLast('.');
        remote_path << "." << other_ext;
        if (clSFTPManager::Get().IsFileExists(remote_path, m_account)) {
            // open this file
            auto other_editor = clSFTPManager::Get().OpenFile(remote_path, m_account);
            event.SetPath(other_editor->GetFileName().GetFullPath());
        }
    }
}

void RemotyWorkspace::RestartCodeLiteRemote(clCodeLiteRemoteProcess* proc, const wxString& context, bool restart)
{
    CHECK_PTR_RET(proc);

    // if running and restart is true, restart codelite-remote
    if (proc->IsRunning() && restart) {
        clDEBUG() << "Stopping codelite-remote..." << endl;
        proc->Stop();
    }

    // make sure we are not running
    if (proc->IsRunning()) {
        clDEBUG() << "codelite-remote is already running" << endl;
        return;
    }

    clDEBUG() << "Starting codelite-remote...(" << context << ") ..." << endl;

    // upload codelite-remote script to the workspace folder
    clSFTPManager::Get().NewFolder(GetRemoteWorkingDir() + "/.codelite", m_account);

    wxString codelite_remote_script;
    codelite_remote_script << GetRemoteWorkingDir() << "/.codelite/codelite-remote";
    clDEBUG() << "Calling proc->StartInteractive(..," << codelite_remote_script << ",..)" << endl;
    proc->StartInteractive(m_account, codelite_remote_script, context);
    clDEBUG() << "Starting codelite-remote...(" << context << ") ... done" << endl;
}

void RemotyWorkspace::OnCodeLiteRemoteListFilesProgress(clCommandEvent& event)
{
    m_workspaceFiles.reserve(event.GetStrings().size() + m_workspaceFiles.size());
    m_workspaceFiles.insert(m_workspaceFiles.end(), event.GetStrings().begin(), event.GetStrings().end());
}

void RemotyWorkspace::OnCodeLiteRemoteListFilesDone(clCommandEvent& event)
{
    wxString message;
    message << _("Remote file system scan completed. Found: ") << m_workspaceFiles.size() << _(" files");
    clGetManager()->SetStatusMessage(message);

    // notify that scan is completed
    clDEBUG() << "Sending wxEVT_WORKSPACE_FILES_SCANNED event..." << endl;
    clWorkspaceEvent event_scan{wxEVT_WORKSPACE_FILES_SCANNED};
    event_scan.SetIsRemote(true);
    EventNotifier::Get()->ProcessEvent(event_scan);
}

void RemotyWorkspace::ScanForWorkspaceFiles()
{
    wxString root_dir = GetRemoteWorkingDir();
    wxString file_extensions = GetSettings().GetSelectedConfig()->GetFileExtensions();
    wxString exclude_file_extensions = GetSettings().GetSelectedConfig()->GetExcludeFilesPattern();
    wxString exclude_patterns = GetSettings().GetSelectedConfig()->GetExecludePaths();

    auto files_exts = ::wxStringTokenize(file_extensions, ";,", wxTOKEN_STRTOK);
    std::unordered_set<wxString> S{files_exts.begin(), files_exts.end()};

    // common file extensions
    S.insert("*.txt");
    S.insert("*.toml");
    S.insert("Rakefile");

    file_extensions.clear();
    for (const auto& s : S) {
        file_extensions << s << ";";
    }
    m_workspaceFiles.clear();

    // use the finder codelite-remote
    m_codeliteRemoteFinder.ListFiles(root_dir, file_extensions, exclude_file_extensions, exclude_patterns);
}

void RemotyWorkspace::OnOpenResourceFile(clCommandEvent& event)
{
    CHECK_EVENT(event);

    // our event
    auto editor = clSFTPManager::Get().OpenFile(event.GetFileName(), m_account);
    if (editor) {
        editor->GetCtrl()->GotoLine(event.GetLineNumber());
    }
}

void RemotyWorkspace::OnShutdown(clCommandEvent& event)
{
    event.Skip();
    DoClose(false);
}

void RemotyWorkspace::OnInitDone(wxCommandEvent& event) { event.Skip(); }

void RemotyWorkspace::ReplaceInFiles(const wxString& root_dir,
                                     const wxString& file_extensions,
                                     const wxString& exclude_patterns,
                                     const wxString& find_what,
                                     const wxString& replace_with,
                                     bool whole_word,
                                     bool icase)
{
    m_replaceInFilesModifiedFiles.clear();
    wxString search_folder = root_dir;
    if (search_folder == "<Workspace Folder>") {
        search_folder = GetRemoteWorkingDir();
    }

    wxStandardID answer = ::PromptForYesNoCancelDialogWithCheckbox(
        _("You are about to execute a remote replace in files\nDo you wish to continue?"),
        "remoty-prompt-before-replace-in-files");
    if (answer != wxID_YES) {
        return;
    }

    m_codeliteRemoteFinder.Replace(
        search_folder, file_extensions, exclude_patterns, find_what, replace_with, whole_word, icase);
}

void RemotyWorkspace::FindInFiles(const wxString& root_dir,
                                  const wxString& file_extensions,
                                  const wxString& exclude_patterns,
                                  const wxString& find_what,
                                  bool whole_word,
                                  bool icase)
{
    m_remoteFinder.SetCodeLiteRemote(&m_codeliteRemoteFinder);
    wxString search_folder = root_dir;
    if (search_folder == "<Workspace Folder>") {
        search_folder = GetRemoteWorkingDir();
    }
    m_remoteFinder.Search(search_folder, exclude_patterns, find_what, file_extensions, whole_word, icase);
}

void RemotyWorkspace::OnCodeLiteRemoteReplaceProgress(clFindInFilesEvent& event)
{
    event.Skip();
    for (const wxString& file : event.GetStrings()) {
        m_replaceInFilesModifiedFiles.insert(file);
    }
}

void RemotyWorkspace::OnCodeLiteRemoteReplaceDone(clFindInFilesEvent& event)
{
    event.Skip();

    // prompt the user to load the modified files
    IEditor::List_t editors;
    clGetManager()->GetAllEditors(editors);

    std::unordered_set<IEditor*> open_editors;
    open_editors.reserve(editors.size());
    for (auto editor : editors) {
        if (editor->IsRemoteFile() && m_replaceInFilesModifiedFiles.count(editor->GetRemotePath())) {
            open_editors.insert(editor);
        }
    }

    // this event will trigger a git refresh
    clFileSystemEvent fs_event{wxEVT_FILES_MODIFIED_REPLACE_IN_FILES};
    EventNotifier::Get()->AddPendingEvent(fs_event);

    wxString message;
    message << _("Remote replace in files completed, would you like to reload the following modified files:\n");
    for (auto editor : editors) {
        message << editor->GetRemotePath() << "\n";
    }

    wxStandardID answer =
        ::PromptForYesNoCancelDialogWithCheckbox(message,
                                                 "remoty-reload-after-replace-in-files",
                                                 _("Reload"),
                                                 _("No"),
                                                 _("Cancel"),
                                                 _("Remember my answer and don't ask me again"),
                                                 wxYES_NO | wxCANCEL | wxICON_QUESTION | wxCANCEL_DEFAULT);
    if (answer != wxID_YES) {
        return;
    }

    wxBusyCursor bc;
    for (auto editor : editors) {
        editor->ReloadFromDisk();
    }
}

void RemotyWorkspace::OnCodeLiteRemoteFindProgress(clFindInFilesEvent& event)
{
    m_remoteFinder.ProcessSearchOutput(event, false);
}

void RemotyWorkspace::OnCodeLiteRemoteFindDone(clFindInFilesEvent& event)
{
    m_remoteFinder.ProcessSearchOutput(event, true);
}

void RemotyWorkspace::OnCodeLiteRemoteBuildOutput(clProcessEvent& event)
{
    DoProcessBuildOutput(event.GetOutput(), false);
}

void RemotyWorkspace::OnCodeLiteRemoteBuildOutputDone(clProcessEvent& event)
{
    DoProcessBuildOutput(event.GetOutput(), true);
    m_buildInProgress = false;
}

void RemotyWorkspace::DoProcessBuildOutput(const wxString& output, bool is_completed)
{
    if (!output.empty()) {
        DoPrintBuildMessage(output);
    }

    if (is_completed) {
        clBuildEvent e(wxEVT_BUILD_PROCESS_ENDED);
        EventNotifier::Get()->AddPendingEvent(e);

        // Notify about build process started
        clBuildEvent eventStopped(wxEVT_BUILD_ENDED);
        EventNotifier::Get()->AddPendingEvent(eventStopped);
    }
}

void RemotyWorkspace::OnLSPOpenFile(LSPEvent& event)
{
    CHECK_EVENT(event);
    auto editor = clSFTPManager::Get().OpenFile(event.GetFileName(), m_account);
    if (!editor) {
        event.Skip();
        return;
    }
    editor->SelectRangeAfter(event.GetLocation().GetRange());
    if (!editor->GetRemoteData()) {
        clWARNING() << "Remote file with remote data ??" << endl;
        return;
    }
    // update the event with the path of the local file
    event.SetFileName(editor->GetRemoteData()->GetLocalPath());
}

wxString RemotyWorkspace::GetName() const { return wxFileName(m_localWorkspaceFile).GetName(); }

bool LSPParams::IsOk() const { return !this->command.empty() && !this->lsp_name.empty(); }

void LSPParams::From(const JSONItem& json)
{
    this->lsp_name = "Remoty." + json["name"].toString();
    this->command = json["command"].toString();
    this->working_directory = json["working_directory"].toString();

    wxArrayString langs_arr = json["languages"].toArrayString();
    this->languages.reserve(langs_arr.size());
    this->languages.insert(languages.end(), langs_arr.begin(), langs_arr.end());
    this->priority = json["priority"].toSize_t(80);

    int env_list_size = json["env"].arraySize();
    for (int i = 0; i < env_list_size; ++i) {
        auto env_entry = json["env"][i];
        wxString name = env_entry["name"].toString();
        wxString value = env_entry["value"].toString();
        if (!name.empty()) {
            this->env.push_back({name, value});
        }
    }
}

void RemotyWorkspace::SetProjectActive(const wxString& name) { wxUnusedVar(name); }

void RemotyWorkspace::OnDownloadFile(clCommandEvent& event)
{
    clDEBUG() << "Downloading file:" << event.GetFileName() << "using account:" << m_account.GetName() << endl;
    CHECK_EVENT(event);
    auto editor = clSFTPManager::Get().OpenFile(event.GetFileName(), m_account);
    if (editor) {
        // update the event with the local file's fullpath
        event.SetFileName(editor->GetFileName().GetFullPath());
        event.Skip(false);
    }
}

void RemotyWorkspace::OpenWorkspace(const wxString& path, const wxString& account) { DoOpen(path, account); }
void RemotyWorkspace::CloseWorkspace()
{
    if (!clWorkspaceManager::Get().IsWorkspaceOpened()) {
        // nothing is opened
        return;
    }

    // Close any opened workspace
    auto frame = EventNotifier::Get()->TopFrame();
    wxCommandEvent eventCloseWsp(wxEVT_COMMAND_MENU_SELECTED, XRCID("close_workspace"));
    eventCloseWsp.SetEventObject(frame);
    frame->GetEventHandler()->ProcessEvent(eventCloseWsp);

    // close any previously opened workspace
    DoClose(true);
}

void RemotyWorkspace::OnReloadWorkspace(clCommandEvent& event)
{
    CHECK_EVENT(event);
    wxString filepath = GetRemoteWorkspaceFile();
    wxString account_name = GetAccount().GetAccountName();

    // close the current workspace
    CloseWorkspace();

    // re-open it
    CallAfter(&RemotyWorkspace::OpenWorkspace, filepath, account_name);
}

IEditor* RemotyWorkspace::OpenFile(const wxString& remote_file_path)
{
    if (!IsOpened())
        return nullptr;
    return clSFTPManager::Get().OpenFile(remote_file_path, m_account);
}

void RemotyWorkspace::OpenAndEditCodeLiteRemoteJson()
{
    wxString remote_file_path = GetRemoteWorkingDir();
    remote_file_path << "/.codelite/codelite-remote.json";
    IEditor* editor = OpenFileInEditor(remote_file_path, false);
    if (editor) {
        return;
    }

    // Could not find the file, prompt the user
    if (clMessageBox(_("Could not find codelite-remote.json file\nWould you like to create one?"),
                     "CodeLite",
                     wxICON_QUESTION | wxYES_NO | wxCANCEL | wxCANCEL_DEFAULT | wxCENTRE) != wxYES) {
        return;
    }

    editor = OpenFileInEditor(remote_file_path, true);
    if (!editor) {
        clMessageBox(_("Failed to open file: ") + remote_file_path, "CodeLite", wxICON_ERROR | wxOK);
        return;
    }
    editor->SetEditorText(DEFAULT_CODELITE_REMOTE_JSON);
}

IEditor* RemotyWorkspace::OpenFileInEditor(const wxString& filepath, bool createIfMissing)
{
    bool exists = FileManager::FileExists(filepath);
    if (!createIfMissing && !exists) {
        return nullptr;
    }

    if (!exists && !FileManager::Create(filepath)) {
        return nullptr;
    }

    // File exists
    auto editor = OpenFile(filepath);
    if (editor) {
        editor->SetActive();
    }
    return editor;
}

void RemotyWorkspace::OnStopFindInFiles(clFindInFilesEvent& event)
{
    event.Skip();
    if (IsOpened() && m_codeliteRemoteFinder.IsRunning()) {
        RestartCodeLiteRemote(&m_codeliteRemoteFinder, CONTEXT_FINDER, true);
        // send event notifying that the search has been cancelled
        m_remoteFinder.NotifySearchCancelled();
    }
}

wxString RemotyWorkspace::MakeSessionName(const SSHAccountInfo& account, const wxString& remote_workspace_file)
{
    // "<user data>/Remoty/Sessions/<host>/<remote workspace path>". This path is different for each host and remote
    // workspace. SessionManager places the session file in the ".codelite" folder next to it.
    // Note: do not use the SFTP download folder: it is deleted when CodeLite exits
    wxFileName remote_file(remote_workspace_file, wxPATH_UNIX);
    wxFileName session_name(clStandardPaths::Get().GetUserDataDir(), remote_file.GetFullName());
    session_name.AppendDir("Remoty");
    session_name.AppendDir("Sessions");
    if (!account.GetHost().empty()) {
        session_name.AppendDir(account.GetHost());
    }
    for (const auto& dir : remote_file.GetDirs()) {
        session_name.AppendDir(dir);
    }
    return session_name.GetFullPath();
}

wxString RemotyWorkspace::GetSessionName() const { return MakeSessionName(m_account, m_remoteWorkspaceFile); }

void RemotyWorkspace::OnRestoreSession(clCommandEvent& event)
{
    event.Skip();

    // Was the last session our remote workspace?
    auto last_workspace = RemotyConfig().GetLastWorkspace();
    if (last_workspace.account.empty() || last_workspace.path.empty()) {
        return;
    }

    auto account = SSHAccountInfo::LoadAccount(last_workspace.account);
    if (account.GetAccountName().empty() || MakeSessionName(account, last_workspace.path) != event.GetString()) {
        return;
    }

    // Our session. The remote machine may not respond, so connect in the background first. The workspace is opened
    // (and its files are restored) once we are connected, see OnRestoreConnected()
    event.Skip(false);
    clDEBUG() << "Remoty: restoring last session, connecting for workspace:" << last_workspace.path << endl;
    m_restoreAccount = last_workspace.account;
    m_restoreWorkspace = last_workspace.path;
    clGetManager()->SetStatusMessage(_("Connecting to the remote machine: ") + m_restoreAccount);
    m_restoreRequestId = clSFTPManager::Get().AsyncAddConnection(m_restoreAccount);
}

void RemotyWorkspace::OnRestoreConnected(clSFTPEvent& event)
{
    if (event.GetRequestId() != m_restoreRequestId) {
        // Not our request
        event.Skip();
        return;
    }
    m_restoreRequestId.reset();

    // The user may have opened another workspace while we were connecting
    if (clWorkspaceManager::Get().IsWorkspaceOpened()) {
        return;
    }
    OpenWorkspace(m_restoreWorkspace, m_restoreAccount);
}

void RemotyWorkspace::OnRestoreConnectError(clSFTPEvent& event)
{
    if (event.GetRequestId() != m_restoreRequestId) {
        // Not our request
        event.Skip();
        return;
    }
    m_restoreRequestId.reset();

    clWARNING() << "Remoty: could not restore workspace:" << m_restoreWorkspace << "." << event.GetString() << endl;
    if (!clWorkspaceManager::Get().IsWorkspaceOpened()) {
        ::clMessageBox(_("Failed to open the remote workspace: ") + m_restoreWorkspace + "\n" + event.GetString(),
                       "CodeLite",
                       wxICON_WARNING | wxCENTER);
    }
}

void RemotyWorkspace::SaveSession()
{
    if (!IsOpened() || m_remoteWorkspaceFile.empty()) {
        return;
    }

    if (!m_sessionPendingFiles.empty()) {
        // The session is still loading: the editors show only part of it. Keep the saved session as it is
        clDEBUG() << "Remoty: session is still loading, not saving it" << endl;
        return;
    }

    IEditor::List_t editors;
    clGetManager()->GetAllEditors(editors);
    auto active_editor = clGetManager()->GetActiveEditor();

    const wxString session_name = GetSessionName();
    SessionEntry session;
    session.SetWorkspaceName(session_name);
    session.SetSelectedTab(0);

    std::vector<TabInfo> tabs;
    for (auto editor : editors) {
        // Keep only the remote files of this workspace
        auto client_data = dynamic_cast<SFTPClientData*>(editor->GetClientData("sftp"));
        if (!client_data || client_data->GetAccountName() != m_account.GetAccountName()) {
            continue;
        }

        if (editor == active_editor) {
            session.SetSelectedTab(static_cast<int>(tabs.size()));
        }

        auto ctrl = editor->GetCtrl();
        TabInfo tab;
        tab.SetFileName(client_data->GetRemotePath());
        tab.SetFirstVisibleLine(ctrl->GetFirstVisibleLine());
        tab.SetCurrentLine(ctrl->GetCurrentLine());
        tabs.push_back(tab);
    }
    session.SetTabInfoArr(tabs);

    if (!SessionManager::Get().Save(session_name, session)) {
        clWARNING() << "Remoty: failed to save session for:" << session_name << endl;
        return;
    }
    clDEBUG() << "Remoty: saved session with" << tabs.size() << "files for:" << session_name << endl;
}

void RemotyWorkspace::OnSaveSession(clCommandEvent& event)
{
    event.Skip();
    if (IsOpened()) {
        // Our session: CodeLite does not need to save its default session
        event.Skip(false);
        SaveSession();
    }
}

void RemotyWorkspace::RestoreSession()
{
    if (!IsOpened()) {
        return;
    }

    m_sessionPendingFiles.clear();
    m_sessionActiveFile.clear();

    // Like CodeLite does for a local workspace: this session is now the "last session". If CodeLite exits while this
    // workspace is open, the next start opens it again (see OnRestoreSession)
    const wxString session_name = GetSessionName();
    SessionManager::Get().SetLastSession(session_name);
    RemotyConfig().SetLastWorkspace({m_account.GetAccountName(), m_remoteWorkspaceFile});

    SessionEntry session;
    SessionManager::Get().GetSession(session_name, session);
    const auto& tabs = session.GetTabInfoArr();
    clDEBUG() << "Remoty: restoring session with" << tabs.size() << "files" << endl;

    clCommandEvent event_loading{wxEVT_SESSION_LOADING};
    EventNotifier::Get()->ProcessEvent(event_loading);

    // Download the files in the background. The files are opened when they are downloaded, see
    // OnSessionFileDownloaded()
    for (size_t i = 0; i < tabs.size(); ++i) {
        const auto& tab = tabs[i];
        if (tab.GetFileName().empty() || !m_sessionPendingFiles.insert({tab.GetFileName(), tab}).second) {
            continue;
        }
        if (static_cast<int>(i) == session.GetSelectedTab()) {
            m_sessionActiveFile = tab.GetFileName();
        }
        clSFTPManager::Get().AsyncDownload(tab.GetFileName(), m_account.GetAccountName());
    }

    if (m_sessionPendingFiles.empty()) {
        DoSessionRestoreCompleted();
    }
}

void RemotyWorkspace::OnSessionFileDownloaded(clSFTPEvent& event)
{
    event.Skip();
    if (!IsOpened() || event.GetAccount() != m_account.GetAccountName()) {
        return;
    }

    auto iter = m_sessionPendingFiles.find(event.GetRemoteFile());
    if (iter == m_sessionPendingFiles.end()) {
        // Not a file from our session
        return;
    }

    TabInfo tab = iter->second;
    m_sessionPendingFiles.erase(iter);

    auto editor = clGetManager()->OpenRemoteFile(event.GetLocalFile(), event.GetRemoteFile(), event.GetAccount());
    if (editor) {
        auto ctrl = editor->GetCtrl();
        ctrl->SetFirstVisibleLine(tab.GetFirstVisibleLine());
        editor->SetCaretAt(ctrl->PositionFromLine(tab.GetCurrentLine()));
    }

    if (m_sessionPendingFiles.empty()) {
        DoSessionRestoreCompleted();
    }
}

void RemotyWorkspace::OnSessionFileDownloadError(clSFTPEvent& event)
{
    event.Skip();
    if (!IsOpened() || event.GetAccount() != m_account.GetAccountName()) {
        return;
    }

    if (m_sessionPendingFiles.erase(event.GetRemoteFile()) == 0) {
        // Not a file from our session
        return;
    }

    clWARNING() << "Remoty: could not restore file:" << event.GetRemoteFile() << "." << event.GetString() << endl;
    if (m_sessionPendingFiles.empty()) {
        DoSessionRestoreCompleted();
    }
}

void RemotyWorkspace::DoSessionRestoreCompleted()
{
    // Select the tab that was active when the session was saved
    if (!m_sessionActiveFile.empty()) {
        IEditor::List_t editors;
        clGetManager()->GetAllEditors(editors);
        for (auto editor : editors) {
            auto client_data = dynamic_cast<SFTPClientData*>(editor->GetClientData("sftp"));
            if (client_data && client_data->GetAccountName() == m_account.GetAccountName() &&
                client_data->GetRemotePath() == m_sessionActiveFile) {
                clGetManager()->SelectPage(editor->GetCtrl());
                break;
            }
        }
        m_sessionActiveFile.clear();
    }

    clCommandEvent event_loaded{wxEVT_SESSION_LOADED};
    EventNotifier::Get()->AddPendingEvent(event_loaded);
}

wxString RemotyWorkspace::GetDebuggerName() const
{
    if (m_settings.GetSelectedConfig()) {
        return m_settings.GetSelectedConfig()->GetDebugger();
    } else {
        return wxEmptyString;
    }
}

void RemotyWorkspace::OnSftpSaveError(clCommandEvent& event)
{
    event.Skip();
    if (!IsOpened()) {
        return;
    }

    // Attempt to reconnect
    wxBusyCursor bc;
    clGetManager()->SetStatusMessage(wxString() << _("Reconnecting to: ") << event.GetSshAccount());
    wxYield();
    if (clSFTPManager::Get().AddConnection(event.GetSshAccount(), true)) {
        clGetManager()->GetActiveEditor()->Save();
    } else {
        ::clMessageBox(_("Failed to save file: ") + event.GetFileName() + "\n" + event.GetString(),
                       "CodeLite (Remoty)",
                       wxICON_WARNING | wxOK | wxCENTRE);
    }
}

void RemotyWorkspace::OnFrameTitle(clCommandEvent& event)
{
    event.Skip();
    if (IsOpened()) {
        wxString current_title = event.GetString();
        wxString new_title;
        new_title << current_title << " (" << GetUnicodeSymbol(IconType::kNetwork) << GetAccount().GetAccountName()
                  << ")";
        event.SetString(new_title);
    }
}

void RemotyWorkspace::OnSftpSaveSuccess(clCommandEvent& event)
{
    event.Skip();
    if (!IsOpened()) {
        return;
    }
    clGetManager()->SetStatusMessage(_("Remote file: ") + event.GetFileName() + _(" successfully saved"));
}

wxString RemotyWorkspace::GetSshAccount() const { return GetAccount().GetAccountName(); }

int RemotyWorkspace::GetIndentWidth()
{
    if (!IsOpened()) {
        return wxNOT_FOUND;
    }

    if (m_indentWidth.has_value()) {
        return *m_indentWidth;
    }

    wxString clang_format_file_path = GetFileName().BeforeLast('/');
    clang_format_file_path << "/.clang-format";

    if (clSFTPManager::Get().IsFileExists(clang_format_file_path, m_account)) {
        // open this file
        wxMemoryBuffer membuf;
        if (!clSFTPManager::Get().AwaitReadFile(clang_format_file_path, m_account.GetAccountName(), &membuf)) {
            m_indentWidth = wxNOT_FOUND;
            return wxNOT_FOUND;
        }
        wxString content{(const char*)membuf.GetData(), wxConvUTF8, membuf.GetDataLen()};
        m_indentWidth = ::GetClangFormatIntProperty(content, "IndentWidth");
        return *m_indentWidth;
    } else {
        m_indentWidth = wxNOT_FOUND;
        return *m_indentWidth;
    }
}

void RemotyWorkspace::OnCreateNew(clWorkspaceEvent& event)
{
    if (!event.IsRemote()) {
        event.Skip();
        return;
    }

    clDEBUG() << "Creating new remote workspace" << endl;
    wxString path = event.GetWorkspacePath();
    wxString name = event.GetWorkspaceName();
    wxString account = event.GetSshAccount();
    CreateNew(path, name, account);
}

std::optional<IWorkspace::CommandResult> RemotyWorkspace::GetCommand(bool for_debug) const
{
    wxUnusedVar(for_debug);
    auto config = m_settings.GetSelectedConfig();
    if (config == nullptr || config->GetExecutable().empty()) {
        return std::nullopt;
    }

    IWorkspace::CommandResult result;
    result.working_directory = config->GetWorkingDirectory().empty() ? GetDir() : config->GetWorkingDirectory();
    result.Add(config->GetExecutable());

    auto command_args = StringUtils::BuildCommandArrayFromString(config->GetArgs());
    if (!command_args.empty()) {
        result.Add(command_args);
    }
    return result;
}
