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
#include "lexer_configuration.h"
#include "outputtabwindow.h"

#include <map>
#include <memory>
#include <vector>

struct FindUsageEntry;
struct FindUsageFile;
class wxSearchCtrl;

/// The results of "Find References", in the same style as the "Search" tab: a summary line, then each file (a header
/// that can be folded) with its matches below it. A filter is shown above the results
class FindUsageTab : public OutputTabWindow
{
    std::vector<LSP::Location> m_locations;
    std::vector<std::unique_ptr<FindUsageEntry>> m_entries; // all the matches
    std::vector<std::unique_ptr<FindUsageFile>> m_files;    // the files, sorted by path. They point to m_entries
    std::map<int, const FindUsageEntry*> m_matchInfo;       // a line of the view -> the match shown on it
    wxSearchCtrl* m_filter = nullptr;
    bool m_hideBuildFolders = true; // hide the results from the build folders (.build-release, ...)
    // A hidden control: the lexer of a file styles its matched lines in it, so they have the colours of the editor
    wxStyledTextCtrl* m_lexerCtrl = nullptr;
    wxString m_lexerCtrlName; // the lexer and the theme of m_lexerCtrl

private:
    void DoAddFileEntries(const wxString& filename, const std::vector<const LSP::Location*>& matches);
    void InitialiseView(const std::vector<LSP::Location>& locations);
    /// Write the matches that pass the filter to the view
    void ApplyFilter();
    /// Remove the text of the view. The results are kept
    void ClearView();
    /// Fold all the files, except the first one
    void FoldResults();
    /// Set the styles of the view: the styles of the "Search" tab
    void SetStyles();
    /// Give the hidden control `m_lexerCtrl` the lexer `lexer` (it is created the first time)
    void PrepareLexerCtrl(LexerConf::Ptr_t lexer);
    /// Find the colours of the matched lines of `file` with the lexer of the file
    void ColourFile(FindUsageFile& file);
    /// Give the matched lines their syntax highlight. Called after the view is styled by the find results styler
    void ApplySyntaxStyles();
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
    void OnThemeChanged(wxCommandEvent& e) override;
    void OnEditorConfigChanged(wxCommandEvent& e);
    void OnStyleNeeded(wxStyledTextEvent& e);
    void OnHoldOpenUpdateUI(wxUpdateUIEvent& e);
    void OnFilter(wxCommandEvent& event);
    void OnWorkspaceClosed(clWorkspaceEvent& event);
    void OnReferences(LSPEvent& event);
    void OnReferencesInProgress(LSPEvent& event);
};
