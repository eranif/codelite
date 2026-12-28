#include "SimpleHtmlListBoxWrapper.h"

#include "Properties/multi_strings_property.h"
#include "Properties/string_property.h"
#include "wxgui_helpers.h"

#include <wx/htmllbox.h>

SimpleHtmlListBoxWrapper::SimpleHtmlListBoxWrapper()
    : wxcWidget(ID_WXSIMPLEHTMLLISTBOX)
{
    // Styles
    PREPEND_STYLE(wxHLB_DEFAULT_STYLE, true);
    PREPEND_STYLE(wxHLB_MULTIPLE, false);

    // Events
    RegisterEventCommand("wxEVT_LISTBOX", _("Process a wxEVT_LISTBOX event, when an item on the list is selected"));
    RegisterEventCommand(
        "wxEVT_LISTBOX_DCLICK", _("Process a wxEVT_LISTBOX_DCLICK event, when the listbox is double-clicked"));
    RegisterEvent("wxEVT_HTML_CELL_CLICKED", "wxHtmlCellEvent", wxTRANSLATE("A wxHtmlCell was clicked. See wxHtmlCellEvent"));
    RegisterEvent(
        "wxEVT_HTML_CELL_HOVER", "wxHtmlCellEvent", wxTRANSLATE("The mouse passed over a wxHtmlCell. See wxHtmlCellEvent"));
    RegisterEvent("wxEVT_HTML_LINK_CLICKED",
                  "wxHtmlLinkEvent",
                  wxTRANSLATE("A wxHtmlCell which contains an hyperlink was clicked. See wxHtmlLinkEvent"));
    SetPropertyString(wxTRANSLATE("Common Settings"), "wxSimpleHtmlListBox");
    Add<MultiStringsProperty>(
        PROP_OPTIONS, wxTRANSLATE("The List Box Items. A semi-colon list of strings. This list may contain HTML fragments"));
    Add<StringProperty>(
        PROP_SELECTION,
        wxT("-1"),
        wxTRANSLATE("The zero-based position of any initially selected string, or -1 if none are to be selected"));

    // Basic name pattern
    m_namePattern = "m_htmlListBox";
    SetName(GenerateName());
}

void SimpleHtmlListBoxWrapper::GetIncludeFile(wxArrayString& headers) const { headers.Add("#include <wx/htmllbox.h>"); }

wxString SimpleHtmlListBoxWrapper::CppCtorCode() const
{
    wxString code;
    wxArrayString options = wxCrafter::Split(PropertyString(PROP_OPTIONS), wxT(";"));

    wxString optionsArr;
    optionsArr << GetName() << wxT("Arr");

    code << wxT("wxArrayString ") << optionsArr << wxT(";\n");
    for (size_t i = 0; i < options.GetCount(); i++) {

        code << optionsArr << wxT(".Add(") << wxCrafter::UNDERSCORE(options.Item(i)) << wxT(");\n");
    }

    code << GetName() << wxT(" = new ") << GetRealClassName() << "(" << GetWindowParent() << wxT(", ") << WindowID()
         << wxT(", ") << wxT("wxDefaultPosition, ") << SizeAsString() << wxT(", ") << optionsArr << wxT(", ")
         << StyleFlags(wxT("0")) << wxT(");\n");
    code << CPPCommonAttributes();

    int sel = wxCrafter::ToNumber(PropertyString(PROP_SELECTION), -1);
    if (sel >= 0 && sel < (int)options.GetCount()) {
        code << GetName() << wxT("->SetSelection(") << PropertyString(PROP_SELECTION) << wxT(");\n");
    }
    return code;
}

wxString SimpleHtmlListBoxWrapper::GetWxClassName() const { return "wxSimpleHtmlListBox"; }

void SimpleHtmlListBoxWrapper::ToXRC(wxString& text, XRC_TYPE type) const
{
    wxArrayString options = wxCrafter::Split(PropertyString(PROP_OPTIONS), wxT(";"));
    text << XRCPrefix() << XRCStyle() << XRCSize() << XRCCommonAttributes() << XRCContentItems() << XRCSelection()
         << XRCSuffix();
}
