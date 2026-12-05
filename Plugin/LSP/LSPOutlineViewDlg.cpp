#include "LSPOutlineViewDlg.h"

#include "WindowUtils.hpp"
#include "bitmap_loader.h"
#include "globals.h"
#include "ieditor.h"
#include "imanager.h"

#include <algorithm>
#include <iterator>
#include <wx/dataview.h>
#include <wx/image.h>
#include <wx/stc/stc.h>
#include <wx/tokenzr.h>
#include <wx/wupdlock.h>

namespace
{
/// How many rows Page Up / Page Down move
constexpr int kPageSize = 10;
/// The space in front of the icon for each level of the outline, in DIP
constexpr int kIndentDip = 12;

#ifdef __WXMAC__
constexpr long kDialogStyle = 0;
#else
constexpr long kDialogStyle = wxCAPTION;
#endif

struct KindInfo {
    const char* name;
    const char* icon; // svgs/<theme>/symbol-<icon>.svg
};

/// The SymbolKind of the protocol, from 1
const KindInfo kKinds[] = {
    {"File", "file"},           {"Module", "namespace"},
    {"Namespace", "namespace"}, {"Package", "namespace"},
    {"Class", "class"},         {"Method", "method"},
    {"Property", "field"},      {"Field", "field"},
    {"Constructor", "method"},  {"Enum", "enum"},
    {"Interface", "interface"}, {"Function", "function"},
    {"Variable", "variable"},   {"Constant", "constant"},
    {"String", "literal"},      {"Number", "literal"},
    {"Boolean", "literal"},     {"Array", "array"},
    {"Object", "object"},       {"Key", "literal"},
    {"Null", "literal"},        {"Enum Member", "enum-member"},
    {"Struct", "struct"},       {"Event", "event"},
    {"Operator", "operator"},   {"Type Parameter", "type-parameter"},
};

const KindInfo* GetKindInfo(const LSP::SymbolInformation& symbol)
{
    const int kind = static_cast<int>(symbol.GetKind());
    return kind >= 1 && kind <= static_cast<int>(std::size(kKinds)) ? &kKinds[kind - 1] : nullptr;
}

wxString GetKindName(const LSP::SymbolInformation& symbol)
{
    const KindInfo* info = GetKindInfo(symbol);
    return info ? wxString(info->name) : wxString();
}

wxString GetIconName(const LSP::SymbolInformation& symbol)
{
    const KindInfo* info = GetKindInfo(symbol);
    return wxString("symbol-") + (info ? info->icon : "object");
}

/// Is each of the `patterns` (in lower case) in the name, the detail or the kind of the symbol?
bool Matches(const LSP::SymbolInformation& symbol, const wxArrayString& patterns)
{
    const wxString text = (symbol.GetName() + " " + symbol.GetDetail() + " " + GetKindName(symbol)).Lower();
    return std::all_of(
        patterns.begin(), patterns.end(), [&text](const wxString& pattern) { return text.Contains(pattern); });
}

/// Is `line` (from 0) inside the symbol?
bool HoldsLine(const LSP::SymbolInformation& symbol, int line)
{
    const LSP::Range& range = symbol.GetEnclosingRange();
    if (range.IsOk()) {
        return range.GetStart().GetLine() <= line && line <= range.GetEnd().GetLine();
    }
    return symbol.GetLocation().GetRange().GetStart().GetLine() == line;
}
} // namespace

LSPOutlineViewDlg::LSPOutlineViewDlg(wxWindow* parent, std::vector<LSP::SymbolInformation> symbols, int caretLine)
    : LSPOutlineViewDlgBase(parent, wxID_ANY, _("Document Outline"), wxDefaultPosition, wxDefaultSize, kDialogStyle)
    , m_symbols(std::move(symbols))
{
    m_searchCtrl->SetDescriptiveText(_("Type to search..."));
    ComputeDepths();
    BindEvents();
    FillList();
    PlaceOver(parent);
    Show();
    ShowRow(FindRowAtLine(caretLine));
    // A shadow and rounded corners (macOS, Windows), after it is shown
    StylePopupWindow(this);
    m_searchCtrl->SetFocus();
}

void LSPOutlineViewDlg::BindEvents()
{
    m_dvListCtrl->Bind(wxEVT_SIZE, &LSPOutlineViewDlg::OnListSize, this);
    m_dvListCtrl->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, &LSPOutlineViewDlg::OnItemActivated, this);
    m_searchCtrl->Bind(wxEVT_TEXT, &LSPOutlineViewDlg::OnText, this);
    // The keys of the search box: the dialog has no buttons to take them
    Bind(wxEVT_CHAR_HOOK, &LSPOutlineViewDlg::OnCharHook, this);
    Bind(wxEVT_ACTIVATE, &LSPOutlineViewDlg::OnActivate, this);
    Bind(wxEVT_CLOSE_WINDOW, &LSPOutlineViewDlg::OnClose, this);
}

void LSPOutlineViewDlg::PlaceOver(const wxWindow* parent)
{
    const wxRect parentRect(parent->ClientToScreen(wxPoint(0, 0)), parent->GetClientSize());
    wxRect ourRect(0, 0, parentRect.GetWidth() / 2, parentRect.GetHeight() / 2);
    ourRect = ourRect.CenterIn(parentRect, wxHORIZONTAL);
    ourRect.SetY(parentRect.GetY());
    SetSize(ourRect);
}

void LSPOutlineViewDlg::ComputeDepths()
{
    m_depths.clear();
    m_depths.reserve(m_symbols.size());
    std::vector<wxString> containers;
    for (const auto& symbol : m_symbols) {
        if (symbol.GetDepth() >= 0) {
            m_depths.push_back(symbol.GetDepth());
            continue;
        }
        while (!containers.empty() && containers.back() != symbol.GetContainerName()) {
            containers.pop_back();
        }
        m_depths.push_back(static_cast<int>(containers.size()));
        containers.push_back(symbol.GetName());
    }
}

wxBitmapBundle LSPOutlineViewDlg::MakeIndentedIcon(const wxBitmapBundle& icon, int depth) const
{
    // The depth is empty space in front of the icon, in physical pixels: the bitmap keeps the scale factor of the
    // screen
    const wxBitmap source = icon.GetBitmapFor(m_dvListCtrl);
    const double scale = source.GetScaleFactor();
    wxImage image = source.ConvertToImage();
    const int indent = depth * wxRound(kIndentDip * scale);
    image.Resize(wxSize(image.GetWidth() + indent, image.GetHeight()), wxPoint(indent, 0));
    wxBitmap bitmap(image);
    bitmap.SetScaleFactor(scale);
    return wxBitmapBundle::FromBitmap(bitmap);
}

wxBitmapBundle LSPOutlineViewDlg::GetSymbolIcon(const LSP::SymbolInformation& symbol, int depth)
{
    const wxString name = GetIconName(symbol);
    const wxBitmapBundle& icon = clGetManager()->GetStdIcons()->GetBundle(name);
    if (depth == 0 || !icon.IsOk()) {
        return icon;
    }
    const auto key = std::make_pair(name, depth);
    auto found = m_indentedIcons.find(key);
    if (found == m_indentedIcons.end()) {
        found = m_indentedIcons.emplace(key, MakeIndentedIcon(icon, depth)).first;
    }
    return found->second;
}

void LSPOutlineViewDlg::AppendSymbol(size_t index, int depth)
{
    const LSP::SymbolInformation& symbol = m_symbols[index];
    wxVector<wxVariant> row;
    row.push_back(wxVariant(wxDataViewIconText(symbol.GetName(), GetSymbolIcon(symbol, depth))));
    // A detail can have more than one line (a signature): one row each
    wxString detail = symbol.GetDetail();
    detail.Replace("\n", " ");
    row.push_back(detail);
    row.push_back(GetKindName(symbol));
    m_dvListCtrl->AppendItem(row, static_cast<wxUIntPtr>(index));
}

wxArrayString LSPOutlineViewDlg::GetPatterns() const
{
    return wxStringTokenize(m_searchCtrl->GetValue().Lower(), " ", wxTOKEN_STRTOK);
}

void LSPOutlineViewDlg::FillList()
{
    const wxArrayString patterns = GetPatterns();
    wxWindowUpdateLocker locker{m_dvListCtrl};
    m_dvListCtrl->DeleteAllItems();
    for (size_t i = 0; i < m_symbols.size(); ++i) {
        if (Matches(m_symbols[i], patterns)) {
            // A search gives a flat list: the parents of a row may not be in it
            AppendSymbol(i, patterns.empty() ? m_depths[i] : 0);
        }
    }
    AutoSizeColumns();
}

void LSPOutlineViewDlg::AutoSizeColumns()
{
    for (unsigned int i = 0; i < m_dvListCtrl->GetColumnCount(); ++i) {
        m_dvListCtrl->GetColumn(i)->SetWidth(wxCOL_WIDTH_AUTOSIZE);
    }
}

void LSPOutlineViewDlg::ShowRow(int row)
{
    if (row < 0 || row >= static_cast<int>(m_dvListCtrl->GetItemCount())) {
        return;
    }
    m_dvListCtrl->SelectRow(row);
    m_dvListCtrl->EnsureVisible(m_dvListCtrl->RowToItem(row));
}

int LSPOutlineViewDlg::FindRowAtLine(int line) const
{
    // The symbols are in the order of the file, a child after its parent: the last one that holds the line is the
    // innermost
    int holding = wxNOT_FOUND;
    int before = wxNOT_FOUND;
    for (size_t i = 0; i < m_symbols.size(); ++i) {
        if (HoldsLine(m_symbols[i], line)) {
            holding = static_cast<int>(i);
        } else if (m_symbols[i].GetLocation().GetRange().GetStart().GetLine() <= line) {
            before = static_cast<int>(i);
        }
    }
    return holding != wxNOT_FOUND ? holding : std::max(before, 0);
}

const LSP::SymbolInformation* LSPOutlineViewDlg::GetSelectedSymbol() const
{
    const wxDataViewItem item = m_dvListCtrl->GetSelection();
    if (!item.IsOk()) {
        return nullptr;
    }
    const size_t index = m_dvListCtrl->GetItemData(item);
    return index < m_symbols.size() ? &m_symbols[index] : nullptr;
}

void LSPOutlineViewDlg::MoveSelection(int delta)
{
    const int count = static_cast<int>(m_dvListCtrl->GetItemCount());
    if (count == 0) {
        return;
    }
    const int row = m_dvListCtrl->GetSelectedRow();
    ShowRow(std::clamp(row == wxNOT_FOUND ? 0 : row + delta, 0, count - 1));
}

int LSPOutlineViewDlg::GetMoveDelta(const wxKeyEvent& event) const
{
    const int code = event.GetKeyCode();
    if (event.GetModifiers() == wxMOD_CONTROL) {
        switch (code) {
        case 'J':
        case 'N':
            return 1;
        case 'K':
        case 'P':
            return -1;
        case 'D':
            return kPageSize;
        case 'U':
            return -kPageSize;
        default:
            return 0;
        }
    }

    switch (code) {
    case WXK_DOWN:
        return 1;
    case WXK_UP:
        return -1;
    case WXK_PAGEDOWN:
        return kPageSize;
    case WXK_PAGEUP:
        return -kPageSize;
    default:
        return 0;
    }
}

bool LSPOutlineViewDlg::HandleKey(const wxKeyEvent& event)
{
    const int code = event.GetKeyCode();
    if (code == WXK_ESCAPE) {
        Finish(false);
        return true;
    }
    if (code == WXK_RETURN || code == WXK_NUMPAD_ENTER) {
        AcceptSelection();
        return true;
    }
    const int delta = GetMoveDelta(event);
    if (delta == 0) {
        return false;
    }
    MoveSelection(delta);
    return true;
}

void LSPOutlineViewDlg::AcceptSelection()
{
    if (GetSelectedSymbol() != nullptr) {
        Finish(true);
    }
}

void LSPOutlineViewDlg::Finish(bool accept)
{
    if (m_done) {
        return;
    }
    m_done = true;
    const LSP::SymbolInformation* symbol = accept ? GetSelectedSymbol() : nullptr;
    Hide();
    if (symbol != nullptr) {
        GotoSymbol(*symbol);
    }
    Destroy(); // Deferred: we may be inside one of our own event handlers
}

void LSPOutlineViewDlg::GotoSymbol(const LSP::SymbolInformation& symbol)
{
    IEditor* editor = clGetManager()->GetActiveEditor();
    if (editor == nullptr || editor->GetCtrl() != GetParent()) {
        return;
    }

    const LSP::Range& range = symbol.GetLocation().GetRange();
    const int line = range.GetStart().GetLine();
    if (line != range.GetEnd().GetLine()) {
        // Different lines: don't select the entire function, just place the caret at its beginning
        editor->SetCaretAt(editor->PosFromLine(line) + range.GetStart().GetCharacter());
        editor->CenterLine(line);
    } else {
        editor->SelectRangeAfter(range);
        editor->CenterLinePreserveSelection(line);
    }
    editor->SetActive();
}

void LSPOutlineViewDlg::OnText(wxCommandEvent& event)
{
    event.Skip();
    FillList();
    ShowRow(0);
}

void LSPOutlineViewDlg::OnCharHook(wxKeyEvent& event)
{
    if (!HandleKey(event)) {
        event.Skip(); // It is typed in the search box
    }
}

void LSPOutlineViewDlg::OnActivate(wxActivateEvent& event)
{
    event.Skip();
    if (!event.GetActive()) {
        // After the event: the focus is still on its way to the other window
        CallAfter(&LSPOutlineViewDlg::Finish, false);
    }
}

void LSPOutlineViewDlg::OnClose(wxCloseEvent& event)
{
    wxUnusedVar(event);
    Finish(false);
}

void LSPOutlineViewDlg::OnListSize(wxSizeEvent& event)
{
    event.Skip();
    AutoSizeColumns();
}

void LSPOutlineViewDlg::OnItemActivated(wxDataViewEvent& event)
{
    wxUnusedVar(event);
    AcceptSelection();
}
