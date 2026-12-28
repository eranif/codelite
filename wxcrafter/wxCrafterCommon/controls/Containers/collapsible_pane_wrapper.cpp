#include "collapsible_pane_wrapper.h"

#include "Properties/bool_property.h"
#include "Properties/string_property.h"
#include "wxgui_defs.h"

#include <wx/collpane.h>

CollapsiblePaneWrapper::CollapsiblePaneWrapper()
    : wxcWidget(ID_WXCOLLAPSIBLEPANE)
{
    RegisterEvent("wxEVT_COMMAND_COLLPANE_CHANGED",
                  "wxCollapsiblePaneEvent",
                  wxTRANSLATE("The user expanded or collapsed the collapsible pane"));
    RegisterEvent("wxEVT_NAVIGATION_KEY", "wxNavigationKeyEvent", wxTRANSLATE("Process a navigation key event"));

    PREPEND_STYLE(wxCP_DEFAULT_STYLE, true);
    PREPEND_STYLE(wxCP_NO_TLW_RESIZE, false);

    SetPropertyString(wxTRANSLATE("Common Settings"), "wxCollapsiblePane");
    Add<StringProperty>(PROP_LABEL, _("Label"), wxTRANSLATE("The label"));
    Add<BoolProperty>(PROP_COLLAPSED, true, wxTRANSLATE("Set the state of the collapsible pane"));
    m_namePattern = "m_collPane";
    SetName(GenerateName());
}

wxcWidget* CollapsiblePaneWrapper::Clone() const { return new CollapsiblePaneWrapper(); }

wxString CollapsiblePaneWrapper::CppCtorCode() const
{
    wxString cppCode = CPPStandardWxCtorWithLabel("wxCP_DEFAULT_STYLE");
    return cppCode;
}

void CollapsiblePaneWrapper::GetIncludeFile(wxArrayString& headers) const { headers.Add("#include <wx/collpane.h>"); }

wxString CollapsiblePaneWrapper::GetWxClassName() const { return "wxCollapsiblePane"; }

void CollapsiblePaneWrapper::ToXRC(wxString& text, XRC_TYPE type) const
{

    text << XRCPrefix() << XRCLabel() << XRCSize() << XRCCommonAttributes();

    if (type == XRC_DESIGNER) {
        text << "<style>wxCP_NO_TLW_RESIZE</style>";

    } else {
        text << XRCStyle() << "<collapsed>" << PropertyString(PROP_COLLAPSED) << "</collapsed>";
    }

    ChildrenXRC(text, type);

    text << XRCSuffix();
}
