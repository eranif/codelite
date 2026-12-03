//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////
//
// copyright            : (C) 2014 Eran Ifrah
// file name            : findusagetab.cpp
//
// -------------------------------------------------------------------------
// A
//              _____           _      _     _ _
//             /  __ \         | |    | |   (_) |
//             | /  \/ ___   __| | ___| |    _| |_ ___
//             | |    / _ \ / _  |/ _ \ |   | | __/ _ )
//             | \__/\ (_) | (_| |  __/ |___| | ||  __/
//              \____/\___/ \__,_|\___\_____/_|\__\___|
//
//                                                  F i l e
//
//    This program is free software; you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation; either version 2 of the License, or
//    (at your option) any later version.
//
//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////

#include "findusagetab.h"

#include "aui/clAuiToolBarArt.h"
#include "clFindResultsStyler.h"
#include "clSTCHelper.hpp"
#include "clStrings.h"
#include "clWorkspaceManager.h"
#include "codelite_events.h"
#include "drawingutils.h"
#include "editor_config.h"
#include "event_notifier.h"
#include "file_logger.h"
#include "globals.h"
#include "imanager.h"
#include "macros.h"
#include "optionsconfig.h"

#include <algorithm>
#include <wx/filename.h>
#include <wx/msgdlg.h>
#include <wx/srchctrl.h>
#include <wx/textfile.h>
#include <wx/tokenzr.h>
#include <wx/wupdlock.h>
#include <wx/xrc/xmlres.h>

/// A match: a line of the view
struct FindUsageEntry {
    const LSP::Location* location = nullptr;
    int lineNumber = 0;        // the line of the match, starting at 1
    wxString text;             // the matched line (empty if it could not be read)
    size_t highlightStart = 0; // the range of `text` to highlight
    size_t highlightLength = 0;
    bool visible = true; // does it pass the filter?
};

/// A file: a header line of the view, and its matches
struct FindUsageFile {
    wxString path; // the full path, as given by the language server. It is shown in the view
    // The path that the filter uses: relative to the workspace folder when it is inside it, so the folders above the
    // workspace do not match the filter
    wxString filterPath;
    bool inBuildFolder = false; // is the file in a build folder of the workspace (.build-release, ...)?
    std::vector<FindUsageEntry*> entries;
};

namespace
{
// The toolbar button (the name is turned into an ID with XRCID)
constexpr const char* kToolHideBuildFolders = "find_usage_hide_build_folders";
// The indicator that highlights the matched text. It is set up by clFindResultsStyler, as in the "Search" tab
constexpr int kMatchIndicator = 1;
// The marker of the match that was opened last (its style is set by clFindResultsStyler)
constexpr int kCurrentMatchMarker = 7;
/// The prefix of a match line: its line number. clFindResultsStyler expects a space at the start of the line, and a
/// ':' after the number
wxString FormatLineNumber(int lineNumber) { return wxString::Format(" %5d: ", lineNumber); }

/// `path` relative to the folder of the workspace, if it is inside it. The paths are compared as strings, so this
/// works for the paths of a remote workspace too
wxString MakeRelativeToWorkspace(const wxString& path)
{
    if (!clWorkspaceManager::Get().IsWorkspaceOpened()) {
        return path;
    }
    wxString dir = clWorkspaceManager::Get().GetWorkspace()->GetDir();
    if (dir.empty()) {
        return path;
    }
    if (!dir.EndsWith("/") && !dir.EndsWith("\\")) {
        dir << wxFileName::GetPathSeparator();
    }
    wxString relative;
    if (path.StartsWith(dir, &relative)) {
        return relative;
    }
    // The other separator (for example, a workspace folder with '\' and a path with '/')
    wxString other = dir;
    other.Last() = other.Last() == '/' ? '\\' : '/';
    if (path.StartsWith(other, &relative)) {
        return relative;
    }
    return path;
}

/// Is `path` (relative to the workspace when it is inside it) in a build folder, a folder whose name starts with
/// ".build" (for example ".build-release" or ".build-debug")?
bool IsInBuildFolder(const wxString& path)
{
    wxString dirs = path;
    dirs.Replace("\\", "/");
    wxArrayString parts = ::wxStringTokenize(dirs.BeforeLast('/'), "/", wxTOKEN_STRTOK);
    for (const wxString& part : parts) {
        if (part.StartsWith(".build")) {
            return true;
        }
    }
    return false;
}

/// The path of a local copy of `path`: `path` itself, or the file downloaded from the remote machine. Empty on error
wxString GetLocalFile(const wxString& path)
{
    if (wxFileName::Exists(path)) {
        return path;
    }
    // not a local file, request for file download
    clCommandEvent event_download{wxEVT_DOWNLOAD_FILE};
    event_download.SetFileName(path);
    clDEBUG() << "Sending event wxEVT_DOWNLOAD_FILE" << endl;
    if (!EventNotifier::Get()->ProcessEvent(event_download)) {
        return wxEmptyString;
    }
    return event_download.GetFileName();
}

/// The length of `text` in the control: the positions of wxStyledTextCtrl are in bytes of UTF-8
int Utf8Length(const wxString& text) { return static_cast<int>(text.ToUTF8().length()); }
} // namespace

FindUsageTab::FindUsageTab(wxWindow* parent)
    : OutputTabWindow(parent, wxID_ANY, SHOW_USAGE)
{
    SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_3DFACE));

    // The width of the horizontal scrollbar is calculated once, when the view is filled
    m_sci->SetScrollWidthTracking(false);
    SetStyles();
    m_sci->Bind(wxEVT_STC_STYLENEEDED, &FindUsageTab::OnStyleNeeded, this);

    // The results cannot be repeated, and the view always shows its first line when it is filled
    m_auiTb->DeleteTool(XRCID("repeat_output"));
    m_auiTb->DeleteTool(XRCID("scroll_on_output"));
    if (DrawingUtils::IsThemeDark()) {
        m_auiTb->SetWindowStyle(m_auiTb->GetWindowStyle() & ~wxAUI_TB_PLAIN_BACKGROUND);
    } else {
        m_auiTb->SetWindowStyle(wxAUI_TB_PLAIN_BACKGROUND);
    }
    clAuiToolBarArt::AddTool(m_auiTb,
                             XRCID(kToolHideBuildFolders),
                             _("Hide Results From Build Folders"),
                             clGetManager()->GetStdIcons()->LoadBitmap("filter"),
                             _("Hide the results from the build folders (the folders whose name starts with .build)"),
                             wxITEM_CHECK);
    m_auiTb->ToggleTool(XRCID(kToolHideBuildFolders), m_hideBuildFolders);
    m_auiTb->Realize();
    Bind(
        wxEVT_TOOL,
        [this](wxCommandEvent& event) {
            m_hideBuildFolders = event.IsChecked();
            ApplyFilter();
        },
        XRCID(kToolHideBuildFolders));
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event) { event.Check(m_hideBuildFolders); },
        XRCID(kToolHideBuildFolders));
    Bind(wxEVT_UPDATE_UI, &FindUsageTab::OnHoldOpenUpdateUI, this, XRCID("hold_pane_open"));

    // The filter, between the toolbar and the results: a match is shown when its file or its matched line contains the
    // text
    m_filter = new wxSearchCtrl(this, wxID_ANY);
    m_filter->SetHint(_("Filter results. Prefix a string with a minus sign (-) to exclude matches."));
    m_filter->ShowCancelButton(true);
    m_filter->Bind(wxEVT_SEARCH, &FindUsageTab::OnFilter, this);
    m_filter->Bind(wxEVT_SEARCH_CANCEL, [this](wxCommandEvent& event) {
        wxUnusedVar(event);
        m_filter->ChangeValue(wxEmptyString);
        ApplyFilter();
    });
    m_vSizer->Insert(1, m_filter, 0, wxEXPAND | wxALL, FromDIP(5));
    m_vSizer->Layout();

    // The editor config changes (e.g. show/hide whitespace) are applied to the view as it is
    EventNotifier::Get()->Bind(wxEVT_EDITOR_CONFIG_CHANGED, &FindUsageTab::OnEditorConfigChanged, this);
    EventNotifier::Get()->Bind(wxEVT_WORKSPACE_CLOSED, &FindUsageTab::OnWorkspaceClosed, this);
    EventNotifier::Get()->Bind(wxEVT_LSP_REFERENCES, &FindUsageTab::OnReferences, this);
    EventNotifier::Get()->Bind(wxEVT_LSP_REFERENCES_INPROGRESS, &FindUsageTab::OnReferencesInProgress, this);
}

FindUsageTab::~FindUsageTab()
{
    m_sci->Unbind(wxEVT_STC_STYLENEEDED, &FindUsageTab::OnStyleNeeded, this);
    EventNotifier::Get()->Unbind(wxEVT_EDITOR_CONFIG_CHANGED, &FindUsageTab::OnEditorConfigChanged, this);
    EventNotifier::Get()->Unbind(wxEVT_WORKSPACE_CLOSED, &FindUsageTab::OnWorkspaceClosed, this);
    EventNotifier::Get()->Unbind(wxEVT_LSP_REFERENCES, &FindUsageTab::OnReferences, this);
    EventNotifier::Get()->Unbind(wxEVT_LSP_REFERENCES_INPROGRESS, &FindUsageTab::OnReferencesInProgress, this);
}

void FindUsageTab::ClearView()
{
    // The lines point to the entries: forget them first
    m_matchInfo.clear();
    m_styler->Reset();
    OutputTabWindow::Clear();
}

void FindUsageTab::Clear()
{
    // The view points to the entries, and the entries to the locations: delete them in this order
    ClearView();
    m_files.clear();
    m_entries.clear();
    m_locations.clear();
}

void FindUsageTab::OnClearAll(wxCommandEvent& e)
{
    wxUnusedVar(e);
    Clear();
}

void FindUsageTab::OnClearAllUI(wxUpdateUIEvent& e) { e.Enable(!m_entries.empty()); }

void FindUsageTab::InitialiseView(const std::vector<LSP::Location>& locations)
{
    Clear();
    SetStyles();

    m_locations = locations;
    // sort by file / location
    std::map<wxString, std::vector<const LSP::Location*>> sorted_entries;
    for (const LSP::Location& location : m_locations) {
        sorted_entries[location.GetPath()].push_back(&location);
    }

    // The lines are read now: the filter needs them
    wxBusyCursor bc;
    for (const auto& [filename, file_matches] : sorted_entries) {
        DoAddFileEntries(filename, file_matches);
    }

    // A new search: show all its results
    m_filter->ChangeValue(wxEmptyString);
    ApplyFilter();
    if (!EditorConfigST::Get()->GetOptions()->GetDontAutoFoldResults()) {
        FoldResults();
    }
}

void FindUsageTab::DoAddFileEntries(const wxString& filename, const std::vector<const LSP::Location*>& matches)
{
    // The file is shown with its full path, from the language server: a remote file is read from a local copy. The
    // build folders are looked for in the path relative to the workspace, so the folders above the workspace do not
    // count
    auto file = std::make_unique<FindUsageFile>();
    file->path = filename;
    file->filterPath = MakeRelativeToWorkspace(filename);
    file->inBuildFolder = IsInBuildFolder(file->filterPath);

    wxTextFile text_buffer;
    const wxString local_file = GetLocalFile(filename);
    if (local_file.empty() || !text_buffer.Open(local_file)) {
        clWARNING() << "Find Usage: failed to read file:" << filename << endl;
    }

    for (const LSP::Location* location : matches) {
        auto entry = std::make_unique<FindUsageEntry>();
        entry->location = location;
        // The numbers of the lines of the locations start at 0
        entry->lineNumber = static_cast<int>(location->GetRange().GetStart().GetLine()) + 1;

        // in case this was a remote file, open the local copy
        if (!local_file.empty()) {
            const_cast<LSP::Location*>(location)->SetPath(local_file);
        }

        const auto& start = location->GetRange().GetStart();
        const auto& end = location->GetRange().GetEnd();
        const size_t line_number = start.GetLine();
        if (text_buffer.IsOpened() && line_number < text_buffer.GetLineCount()) {
            entry->text = text_buffer.GetLine(line_number);
            // a match that spans several lines is not highlighted
            const bool single_line = start.GetLine() == end.GetLine() && end.GetCharacter() >= start.GetCharacter();
            if (single_line && static_cast<size_t>(start.GetCharacter()) < entry->text.length()) {
                entry->highlightStart = start.GetCharacter();
                entry->highlightLength = std::min<size_t>(
                    end.GetCharacter() - start.GetCharacter(), entry->text.length() - entry->highlightStart);
            }
        }
        file->entries.push_back(entry.get());
        m_entries.push_back(std::move(entry));
    }
    m_files.push_back(std::move(file));
}

void FindUsageTab::ApplyFilter()
{
    wxString filter = m_filter->GetValue().Lower();
    bool hasFilter = !filter.empty();
    bool isExcludePattern = !filter.empty() && filter[0] == '-';
    if (isExcludePattern) {
        filter = filter.Mid(1);
        hasFilter = !filter.empty();
    }

    wxWindowUpdateLocker locker{m_sci};
    ClearView();

    // The first line is the summary, the files and their matches follow. The files are separated by an empty line
    wxString text;
    int line = 1;
    size_t shownMatches = 0;
    size_t shownFiles = 0;
    for (const auto& file : m_files) {
        const wxString fileLower = file->filterPath.Lower();
        const bool hidden_folder = m_hideBuildFolders && file->inBuildFolder;
        bool any_visible = false;
        for (FindUsageEntry* entry : file->entries) {
            const bool matches = fileLower.Contains(filter) || entry->text.Lower().Contains(filter);
            entry->visible = !hidden_folder && (!hasFilter || matches != isExcludePattern);
            any_visible = any_visible || entry->visible;
        }
        if (!any_visible) {
            continue;
        }

        if (shownFiles > 0) {
            text << "\n";
            ++line;
        }
        text << file->path << "\n";
        ++line;
        ++shownFiles;
        for (const FindUsageEntry* entry : file->entries) {
            if (!entry->visible) {
                continue;
            }
            text << FormatLineNumber(entry->lineNumber) << entry->text << "\n";
            m_matchInfo.insert({line, entry});
            ++line;
            ++shownMatches;
        }
    }

    wxString summary;
    if (m_entries.empty()) {
        summary = _("No references found");
    } else {
        const int references = static_cast<int>(m_entries.size());
        const int files = static_cast<int>(m_files.size());
        summary = wxString::Format(_("Found %s in %s"),
                                   wxString::Format(wxPLURAL("%d reference", "%d references", references), references),
                                   wxString::Format(wxPLURAL("%d file", "%d files", files), files));
        if (shownMatches != m_entries.size()) {
            const int shown = static_cast<int>(shownMatches);
            summary << ". "
                    << wxString::Format(wxPLURAL("Showing %d reference", "Showing %d references", shown), shown);
        }
    }

    m_sci->SetReadOnly(false);
    m_sci->AppendText("=== " + summary + " ===\n" + text);
    m_sci->SetReadOnly(true);

    // Highlight the matched text of each line
    m_sci->SetIndicatorCurrent(kMatchIndicator);
    for (const auto& [match_line, entry] : m_matchInfo) {
        if (entry->highlightLength == 0) {
            continue;
        }
        const wxString prefix = FormatLineNumber(entry->lineNumber) + entry->text.Left(entry->highlightStart);
        const int start = m_sci->PositionFromLine(match_line) + Utf8Length(prefix);
        m_sci->IndicatorFillRange(start, Utf8Length(entry->text.Mid(entry->highlightStart, entry->highlightLength)));
    }

    // The fold levels are set by the styler: style the whole text now, so the files can be folded at once
    m_sci->Colourise(0, -1);
    m_sci->SetFirstVisibleLine(0);
    clSTCHelper::UpdateScrollbarWidth(m_sci);
}

void FindUsageTab::SetStyles() { m_styler->SetStyles(m_sci); }

void FindUsageTab::FoldResults()
{
    // A file is a fold header with the level 2 (see clFindResultsStyler)
    bool first = true;
    for (int line = 0; line < m_sci->GetLineCount(); ++line) {
        const int level = m_sci->GetFoldLevel(line);
        if (!(level & wxSTC_FOLDLEVELHEADERFLAG) || (level & wxSTC_FOLDLEVELNUMBERMASK) != 2) {
            continue;
        }
        if (first) {
            first = false;
            continue;
        }
        if (m_sci->GetFoldExpanded(line)) {
            m_sci->ToggleFold(line);
        }
    }
}

void FindUsageTab::OnStyleNeeded(wxStyledTextEvent& e) { m_styler->StyleText(m_sci, e, false); }

void FindUsageTab::OnMouseDClick(wxStyledTextEvent& e)
{
    int clickedLine = wxNOT_FOUND;
    m_styler->HitTest(m_sci, e, clickedLine);

    // Did we click on a line that can be folded (a file)?
    const int toggleLine = m_styler->TestToggle(m_sci, e);
    if (toggleLine != wxNOT_FOUND) {
        m_sci->ToggleFold(toggleLine);
    } else {
        OpenMatch(clickedLine);
    }
}

void FindUsageTab::OpenMatch(int line)
{
    auto iter = m_matchInfo.find(line);
    if (iter == m_matchInfo.end()) {
        return;
    }
    const FindUsageEntry* entry = iter->second;

    // Mark the line of the match that is opened
    m_sci->MarkerDeleteAll(kCurrentMatchMarker);
    m_sci->MarkerAdd(line, kCurrentMatchMarker);
    m_sci->EnsureVisible(line);

    // prepare the "after-file-is-loaded" callback
    const wxFileName fn(entry->location->GetPath());
    auto range = entry->location->GetRange();
    auto callback = [=](IEditor* editor) {
        editor->GetCtrl()->ClearSelections();
        editor->SelectRangeAfter(range);
    };

    if (fn.FileExists()) {
        // default behaviour
        CallAfter([fn, callback = std::move(callback)]() {
            clGetManager()->OpenFileAndAsyncExecute(fn.GetFullPath(), std::move(callback));
        });
        return;
    }

    // the file does not exist
    clCommandEvent open_file_event{wxEVT_OPEN_FILE};
    open_file_event.SetFileName(entry->location->GetPath());
    if (!EventNotifier::Get()->ProcessEvent(open_file_event)) {
        ::wxMessageBox(
            _("Failed to open file: ") + entry->location->GetPath(), "CodeLite", wxOK | wxOK_DEFAULT | wxICON_ERROR);
        return;
    }

    CallAfter([fn = open_file_event.GetFileName(), callback = std::move(callback)]() {
        clGetManager()->OpenFileAndAsyncExecute(fn, std::move(callback));
    });
}

void FindUsageTab::OnHoldOpenUpdateUI(wxUpdateUIEvent& e)
{
    if (EditorConfigST::Get()->GetOptions()->GetHideOutputPaneOnUserClick()) {
        e.Enable(true);
        e.Check(EditorConfigST::Get()->GetOptions()->GetHideOutputPaneNotIfReferences());
    } else {
        e.Enable(false);
        e.Check(false);
    }
}

void FindUsageTab::OnFilter(wxCommandEvent& event)
{
    event.Skip();
    ApplyFilter();
}

void FindUsageTab::RestyleView()
{
    // The text does not change: the folds, the marker of the current match, the highlight of the matches and the
    // scroll position stay. The styler styles the whole text again (with the same fold levels)
    m_styler->Reset();
    m_sci->Colourise(0, -1);
}

void FindUsageTab::OnThemeChanged(wxCommandEvent& e)
{
    e.Skip();
    SetStyles();
    RestyleView();
}

void FindUsageTab::OnEditorConfigChanged(wxCommandEvent& e)
{
    // This event is sent often (every time that the editor config is saved): only apply the settings to the view
    e.Skip();
    SetStyles();
    RestyleView();
}

void FindUsageTab::OnWorkspaceClosed(clWorkspaceEvent& event)
{
    event.Skip();
    Clear();
}

void FindUsageTab::OnReferences(LSPEvent& event)
{
    event.Skip();
    InitialiseView(event.GetLocations());

    // ensure that this view is shown
    clGetManager()->ShowOutputPane(SHOW_USAGE);
}

void FindUsageTab::OnReferencesInProgress(LSPEvent& event)
{
    event.Skip();
    Clear();
}
