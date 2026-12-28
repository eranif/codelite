#include "grid_row_wrapper.h"

#include "Properties/category_property.h"
#include "Properties/int_property.h"
#include "Properties/string_property.h"
#include "wxgui_helpers.h"

GridRowWrapper::GridRowWrapper()
    : wxcWidget(ID_WXGRIDROW)
{
    m_styles.Clear();
    m_sizerFlags.Clear();
    m_properties.Clear();

    SetPropertyString(wxTRANSLATE("Common Settings"), "wxGridRow");
    Add<CategoryProperty>(wxTRANSLATE("wxGrid Row"));
    Add<StringProperty>(PROP_NAME, _("My Row"), wxTRANSLATE("The Row Label"));
    Add<IntProperty>(PROP_HEIGHT, -1, wxTRANSLATE("Sets the height of the row\nDefault -1 fits to the label height"));

    m_namePattern = "Row";
    SetName(GenerateName());
}

wxcWidget* GridRowWrapper::Clone() const { return new GridRowWrapper(); }

wxString GridRowWrapper::CppCtorCode() const { return ""; }

void GridRowWrapper::GetIncludeFile(wxArrayString& headers) const { wxUnusedVar(headers); }

wxString GridRowWrapper::GetWxClassName() const { return ""; }

void GridRowWrapper::ToXRC(wxString& text, XRC_TYPE type) const
{
    wxUnusedVar(type);
    text << "<row>"
         << "<name>" << wxCrafter::CDATA(GetName()) << "</name>"
         << "<rowsize>" << PropertyInt(PROP_HEIGHT, -1) << "</rowsize>"
         << "</row>";
}

wxString GridRowWrapper::Code(int rowIndex) const
{
    wxString cppCode;
    cppCode << GetParent()->GetName() << wxT("->SetRowLabelValue(") << rowIndex << wxT(", ")
            << wxCrafter::UNDERSCORE(GetName()) << wxT(");\n");
    int height = PropertyInt(PROP_HEIGHT, -1);
    if (height != -1) {
        cppCode << GetParent()->GetName() << wxT("->SetRowSize(") << rowIndex << ", " << height << ");\n";
    }
    return cppCode;
}
