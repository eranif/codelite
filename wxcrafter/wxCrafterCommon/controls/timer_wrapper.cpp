#include "timer_wrapper.h"

#include "Properties/bool_property.h"
#include "Properties/category_property.h"
#include "Properties/int_property.h"
#include "Properties/string_property.h"
#include "wxgui_helpers.h"

TimerWrapper::TimerWrapper()
    : wxcWidget(ID_WXTIMER)
{
    m_styles.Clear();
    m_properties.Clear();
    m_sizerFlags.Clear();

    SetPropertyString(wxTRANSLATE("Common Settings"), "wxTimer");
    Add<CategoryProperty>(wxTRANSLATE("wxTimer"));
    Add<StringProperty>(PROP_NAME, "", wxTRANSLATE("Control name"));
    Add<IntProperty>(PROP_INTERVAL, 1000, wxTRANSLATE("Sets the current interval for the timer (in milliseconds)"));
    Add<BoolProperty>(PROP_START_TIMER, true, wxTRANSLATE("Start the timer"));
    Add<BoolProperty>(PROP_ONE_SHOT_TIMER,
                      false,
                      wxTRANSLATE("A one shot timer - sets whether the timer event is called repeatedly or only once"));
    RegisterEvent("wxEVT_TIMER", "wxTimerEvent", wxTRANSLATE("Process a timer event"));

    m_namePattern = "m_timer";
    SetName(GenerateName());
}

wxcWidget* TimerWrapper::Clone() const { return new TimerWrapper(); }

wxString TimerWrapper::CppCtorCode() const
{
    int interval = wxCrafter::ToNumber(PropertyString(PROP_INTERVAL), 1000);
    wxString cppCode;
    cppCode << GetName() << " = new " << GetRealClassName() << ";\n";
    if (IsPropertyChecked(PROP_START_TIMER)) {
        cppCode << GetName() << "->Start(" << interval << ", " << PropertyBool(PROP_ONE_SHOT_TIMER) << ");\n";
    }
    return cppCode;
}

void TimerWrapper::GetIncludeFile(wxArrayString& headers) const { headers.Add("#include <wx/timer.h>"); }

wxString TimerWrapper::GetWxClassName() const { return "wxTimer"; }

void TimerWrapper::ToXRC(wxString& text, XRC_TYPE type) const
{
    // Not supported
    wxUnusedVar(text);
    wxUnusedVar(type);
}

wxString TimerWrapper::CppDtorCode() const
{
    wxString cppCode;
    cppCode << "    " << GetName() << "->Stop();\n";
    cppCode << "    wxDELETE( " << GetName() << " );\n";
    return cppCode;
}
