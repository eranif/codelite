#include "AuiToolBarTopLevel.h"

#include "Properties/category_property.h"
#include "Properties/string_property.h"
#include "Properties/virtual_folder_property.h"
#include "Properties/winid_property.h"

#include "xy_pair.h"

#include <wx/aui/auibar.h>

AuiToolBarTopLevelWrapper::AuiToolBarTopLevelWrapper()
    : TopLevelWinWrapper(ID_WXAUITOOLBARTOPLEVEL)
{
    m_properties.Clear();
    m_sizerFlags.Clear();

    SetPropertyString(wxTRANSLATE("Common Settings"), "wxAuiToolBar");

    Add<CategoryProperty>(wxTRANSLATE("wxAuiToolBar"));
    Add<WinIdProperty>();
    Add<StringProperty>(PROP_NAME, "", wxTRANSLATE("The generated C++ class name"));
    Add<StringProperty>(PROP_SIZE,
                        "-1,-1",
                        wxTRANSLATE("The control size. It is recommended to leave it as -1,-1 and let\n"
                          "the sizers calculate the best size for the window"));
    Add<StringProperty>(PROP_TOOLTIP, "", wxTRANSLATE("Tooltip"));

    Add<CategoryProperty>(wxTRANSLATE("Inherited C++ Class Properties"));
    Add<StringProperty>(PROP_INHERITED_CLASS,
                        "",
                        wxTRANSLATE("Inherited class name\nFill this field to generate a class that inherits from the "
                          "base class,\nwhere you should place all your application logic.\ne.g. for a "
                          "generated class 'FooDialogBase', you might enter 'FooDialog' here."));
    Add<StringProperty>(
        PROP_FILE,
        "",
        wxTRANSLATE("The name for the inherited class's files (without any file extension).\nwxCrafter will generate a "
          "$(FILE).cpp and $(FILE).hpp\ne.g. for an inherited class 'FooDialog', you might enter 'foodialog' here."));
    Add<StringProperty>(
        PROP_CLASS_DECORATOR, "", wxTRANSLATE("MSW Only\nC++ macro decorator - allows exporting this class from a DLL"));

    if (m_properties.Contains(PROP_NAME)) {
        m_properties.Item(PROP_NAME)->SetTooltip(wxTRANSLATE("The generated C++ class name"));
    }

    Add<VirtualFolderProperty>(
        PROP_VIRTUAL_FOLDER,
        "",
        wxTRANSLATE(
            "CodeLite's virtual folder for the generated files\n ** Click to select different virtual folder **"));

    Add<CategoryProperty>(wxTRANSLATE("Control Specific Settings"));
    Add<StringProperty>(PROP_BITMAP_SIZE, "16,16", wxTRANSLATE("Sets the default size of each tool bitmap"));
    Add<StringProperty>(PROP_MARGINS, "-1,-1", wxTRANSLATE("Set the values to be used as margins for the toolbar."));

    PREPEND_STYLE_FALSE(wxAUI_TB_TEXT);
    PREPEND_STYLE_FALSE(wxAUI_TB_NO_TOOLTIPS);
    PREPEND_STYLE_FALSE(wxAUI_TB_NO_AUTORESIZE);
    PREPEND_STYLE_FALSE(wxAUI_TB_GRIPPER);
    PREPEND_STYLE_FALSE(wxAUI_TB_OVERFLOW);
    PREPEND_STYLE_FALSE(wxAUI_TB_VERTICAL);
    PREPEND_STYLE_FALSE(wxAUI_TB_HORZ_LAYOUT);
    PREPEND_STYLE_FALSE(wxAUI_TB_HORZ_TEXT);
    PREPEND_STYLE_TRUE(wxAUI_TB_DEFAULT_STYLE);
    PREPEND_STYLE_TRUE(wxAUI_TB_PLAIN_BACKGROUND);

    m_namePattern = "m_auibar";
    SetName(GenerateName());
}

wxString AuiToolBarTopLevelWrapper::BaseCtorDecl() const
{
    wxString code;
    code << "    " << CreateBaseClassName() << "(wxWindow *parent, wxWindowID id = " << WindowID()
         << ", const wxPoint &position = wxDefaultPosition"
         << ", const wxSize &size = " << SizeAsString() << ", long style = " << StyleFlags("wxAUI_TB_DEFAULT_STYLE")
         << ");\n";
    return code;
}

wxString AuiToolBarTopLevelWrapper::BaseCtorImplPrefix() const
{
    wxString code;
    code << CreateBaseClassName() << "::" << CreateBaseClassName() << "("
         << "wxWindow *parent, "
         << "wxWindowID id, "
         << "const wxPoint &position, "
         << "const wxSize &size, "
         << "long style"
         << ")\n"
         << "    : " << GetRealClassName() << "(parent, id, position, size, style)\n";
    return code;
}

wxcWidget* AuiToolBarTopLevelWrapper::Clone() const { return new AuiToolBarTopLevelWrapper(); }

wxString AuiToolBarTopLevelWrapper::CppCtorCode() const
{
    wxString code;
    XYPair pr(PropertyString(PROP_BITMAP_SIZE), 16, 16);
    code << "SetToolBitmapSize(wxSize" << pr.ToString(true) << ");\n";

    XYPair margins(PropertyString(PROP_MARGINS), -1, -1);
    if (margins != XYPair(-1, -1)) {
        code << "    SetMargins(" << margins.ToString() << ");\n";
    }
    return code;
}

wxString AuiToolBarTopLevelWrapper::DesignerXRC(bool forPreviewDialog) const
{
    wxString text;
    text << "<object class=\"wxPanel\" name=\"PreviewPanel\">"
         << "<size>-1,-1</size>"
         // Fake a sizer
         << "<object class=\"wxBoxSizer\">"
         << "<orient>wxVERTICAL</orient>"
         << "<object class=\"sizeritem\">"
         << "<flag>wxALL|wxALIGN_CENTER_HORIZONTAL|wxEXPAND</flag>"
         << "<border>0</border>";

    ToXRC(text, XRC_DESIGNER);

    text << "</object>"  // sizeritem
         << "</object>"  // wxBoxSizer
         << "</object>"; // PreviewPanel
    WrapXRC(text);
    return text;
}

wxString AuiToolBarTopLevelWrapper::DoGenerateClassMember() const { return GenerateClassMembers(this); }

void AuiToolBarTopLevelWrapper::GetIncludeFile(wxArrayString& headers) const { BaseGetIncludeFile(headers); }

wxString AuiToolBarTopLevelWrapper::GetWxClassName() const { return "wxAuiToolBar"; }

void AuiToolBarTopLevelWrapper::ToXRC(wxString& text, XRC_TYPE type) const
{
    if (type == XRC_PREVIEW) {
        text << "<object class=\"wxPanel\" name=\"" << GetName() << "\">"
             << "<size>-1,-1</size>"
             // Fake a sizer
             << "<object class=\"wxBoxSizer\">"
             << "<orient>wxVERTICAL</orient>"
             << "<object class=\"sizeritem\">"
             << "<flag>wxALL|wxALIGN_CENTER_HORIZONTAL|wxEXPAND</flag>"
             << "<border>5</border>";
    }
    XYPair prSize(PropertyString(PROP_BITMAP_SIZE), 16, 16);
    XYPair prMargins(PropertyString(PROP_MARGINS), -1, -1);

    if (type == XRC_PREVIEW) {
        // IN Preview Mode, append to the class name
        // a number to distinguish it from the panel
        // that we added earlier in this function
        text << "<object class=\"" << GetWxClassName() << "\" name=\"" << GetName() << "1"
             << "\">";
    } else {
        text << XRCPrefix();
    }
    text << XRCStyle() << XRCCommonAttributes() << "<bitmapsize>" << prSize.ToString() << "</bitmapsize>";

    if (prMargins != XYPair(-1, -1)) {
        text << "<margins>" << prMargins.ToString() << "</margins>";
    }

    ChildrenXRC(text, type);
    text << XRCSuffix();

    if (type == XRC_PREVIEW) {
        text << "</object>"  // sizeritem
             << "</object>"  // wxBoxSizer
             << "</object>"; // PreviewPanel
        WrapXRC(text);
    }
}

void AuiToolBarTopLevelWrapper::DoGenerateExtraFunctions(wxString& decl, wxString& impl) const
{
    GenerateExtraFunctions(this, decl, impl);
}
