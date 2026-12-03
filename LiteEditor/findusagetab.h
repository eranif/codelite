//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////
//
// copyright            : (C) 2013 by Eran Ifrah
// file name            : findusagetab.h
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

#pragma once

#include "LSP/LSPEvent.h"
#include "LSP/basic_types.h"
#include "clWorkspaceEvent.hpp"
#include "outputtabwindow.h"

#include <map>
#include <memory>
#include <vector>

struct FindUsageEntry;
struct FindUsageFile;
class clSFTPEvent;
class wxSearchCtrl;

/// The results of "Find References", in the same style as the "Search" tab: a summary line, then each file (a header
/// that can be folded) with its matches below it. A filter is shown above the results.
///
/// The files are collapsed. A file is read when it is expanded for the first time (a remote file in the background),
/// and it is opened in the editor only when one of its matches is clicked. The filter applies to the paths of the files
class FindUsageTab : public OutputTabWindow
{
    std::vector<LSP::Location> m_locations;
    std::vector<std::unique_ptr<FindUsageEntry>> m_entries; // all the matches
    std::vector<std::unique_ptr<FindUsageFile>> m_files;    // the files, sorted by path. They point to m_entries
    std::map<int, const FindUsageEntry*> m_matchInfo;       // a line of the view -> the match shown on it
    std::map<int, FindUsageFile*> m_fileLines;              // a line of the view -> the file whose header it is
    wxSearchCtrl* m_filter = nullptr;
    bool m_hideBuildFolders = true; // hide the results from the build folders (.build-release, ...)

private:
    void DoAddFileEntries(const wxString& filename, const std::vector<const LSP::Location*>& matches);
    void InitialiseView(const std::vector<LSP::Location>& locations);
    /// Write the files that pass the filter to the view, with their matches
    void ApplyFilter();
    /// Remove the text of the view. The results are kept
    void ClearView();
    /// Read the files that are expanded and were not read yet
    void LoadExpandedFiles();
    /// Read the matched lines of `file`. A remote file is read in the background
    void LoadFile(FindUsageFile& file);
    /// Set the matched lines of `file` from the lines of its content, and show them
    void SetFileContent(FindUsageFile& file, const wxArrayString& lines);
    /// Write the match lines of `file` again: with their text, or with `message` if it is not empty
    void UpdateFileLines(const FindUsageFile& file, const wxString& message = wxEmptyString);
    /// Highlight the match of `entry`, shown on `line` of the view
    void HighlightMatch(int line, const FindUsageEntry& entry);
    /// The file of `path` that is being read, or nullptr
    FindUsageFile* FindReadingFile(const wxString& path) const;
    /// Set the styles of the view: the styles of the "Search" tab
    void SetStyles();
    /// Style the text of the view again, without writing it again (after the styles changed)
    void RestyleView();
    /// Open the match shown on `line` of the view
    void OpenMatch(int line);

public:
    explicit FindUsageTab(wxWindow* parent);
    ~FindUsageTab() override;

protected:
    void Clear() override;
    void OnClearAll(wxCommandEvent& e) override;
    void OnClearAllUI(wxUpdateUIEvent& e) override;
    void OnMouseDClick(wxStyledTextEvent& e) override;
    void OnMarginClick(wxStyledTextEvent& e) override;
    void OnCollapseAll(wxCommandEvent& e) override;
    void OnThemeChanged(wxCommandEvent& e) override;
    void OnEditorConfigChanged(wxCommandEvent& e);
    void OnStyleNeeded(wxStyledTextEvent& e);
    void OnHoldOpenUpdateUI(wxUpdateUIEvent& e);
    void OnFilter(wxCommandEvent& event);
    void OnWorkspaceClosed(clWorkspaceEvent& event);
    void OnReferences(LSPEvent& event);
    void OnReferencesInProgress(LSPEvent& event);
    void OnRemoteFileRead(clSFTPEvent& event);
    void OnRemoteFileReadError(clSFTPEvent& event);
};
