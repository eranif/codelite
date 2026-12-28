#include "spin_ctrl_wrapper.h"

#include "Properties/string_property.h"
#include "wxgui_defs.h"
#include "wxgui_helpers.h"
#include "xml/xmlutils.h"

#include <wx/spinctrl.h>

SpinCtrlWrapper::SpinCtrlWrapper()
    : SpinWrapperBase(ID_WXSPINCTRL)
{
    PREPEND_STYLE_TRUE(wxSP_ARROW_KEYS);
    PREPEND_STYLE_FALSE(wxSP_WRAP);

    RegisterEvent(wxT("wxEVT_SPINCTRL"),
                  wxT("wxSpinEvent"),
                  wxTRANSLATE("Generated whenever the numeric value of the spinctrl is updated"));
    RegisterEventCommand(wxT("wxEVT_COMMAND_TEXT_UPDATED"),
                         _("Process a wxEVT_COMMAND_TEXT_UPDATED event, when the spinCtrl text changes."));

    SetPropertyString(wxTRANSLATE("Common Settings"), "wxSpinCtrl");
    Add<StringProperty>(PROP_VALUE, wxT("0"), wxTRANSLATE("The initial value"));
    Add<StringProperty>(PROP_MINVALUE, wxT("0"), wxTRANSLATE("Minimal value"));
    Add<StringProperty>(PROP_MAXVALUE, wxT("100"), wxTRANSLATE("Maximal value"));

    m_namePattern = wxT("m_spinCtrl");
    SetName(GenerateName());
}

wxcWidget* SpinCtrlWrapper::Clone() const { return new SpinCtrlWrapper(); }

wxString SpinCtrlWrapper::CppCtorCode() const
{
    wxString code;
    wxString min, max;
    int imin, imax, val;
    EnsureSaneValues(min, max, imin, imax, val);

    code << CPPStandardWxCtorWithValue(wxT("wxSP_ARROW_KEYS"));
    code << GetName() << wxT("->SetRange(") << min << wxT(", ") << max << wxT(");\n");
    // Set the value again now the range has been set: a value >100 (the default max) would previously have been
    // rejected
    code << GetName() << wxT("->SetValue(") << val << wxT(");\n");
    return code;
}

void SpinCtrlWrapper::GetIncludeFile(wxArrayString& headers) const { headers.Add(wxT("#include <wx/spinctrl.h>")); }

wxString SpinCtrlWrapper::GetWxClassName() const { return wxT("wxSpinCtrl"); }

void SpinCtrlWrapper::ToXRC(wxString& text, XRC_TYPE type) const
{
    wxString min, max;
    int imin, imax, val;
    EnsureSaneValues(min, max, imin, imax, val);

    // build the xrc prefix. notice that we don't use the "subclass" property
    // see: https://github.com/eranif/codelite/issues/3054
    wxString xrc_prefix;
    xrc_prefix << "<object class=\"" << GetWxClassName() << "\" name=\"" << wxCrafter::XMLEncode(GetName()) << "\">";

    text << xrc_prefix << XRCStyle() << XRCSize() << XRCCommonAttributes() << wxT("<value>")
         << wxCrafter::XMLEncode(wxCrafter::ToString(val)) << wxT("</value>") << wxT("<min>")
         << wxCrafter::XMLEncode(min) << wxT("</min>") << wxT("<max>") << wxCrafter::XMLEncode(max) << wxT("</max>")
         << XRCSuffix();
}
