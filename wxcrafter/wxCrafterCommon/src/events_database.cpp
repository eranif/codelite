#include "events_database.h"

#include "wxgui_helpers.h"

void ConnectDetails::GenerateFunctionName(const wxString& controlName)
{
    wxString member = controlName;
    member.StartsWith("m_", &member);
    member.StartsWith("_", &member);

    wxString str = m_eventName;
    str.Replace("wxEVT_", "");

    str = wxCrafter::CamelCase(str);
    wxString camelCaseControlName = wxCrafter::CamelCase(member);

    m_functionNameAndSignature.Clear();
    m_functionNameAndSignature << "On" << camelCaseControlName << str << "(" << m_eventClass << "& event)";
}

void ConnectDetails::MakeSignatureForName(const wxString& name)
{
    wxString tmpname = name;
    tmpname.Trim().Trim(false);
    if (tmpname.IsEmpty())
        return;

    m_functionNameAndSignature.Clear();
    m_functionNameAndSignature << name << "(" << m_eventClass << "& event)";
}

wxString ConnectDetails::GetFunctionDecl() const
{
    wxString decl;
    decl << "    void " << GetFunctionNameAndSignature() << " override;"
         << "\n";
    wxCrafter::WrapInIfBlock(GetIfBlock(), decl);
    return decl;
}

wxString ConnectDetails::GetFunctionImpl(const wxString& classname) const
{
    wxString impl;
    impl << "void " << classname << "::" << GetFunctionNameAndSignature();
    impl << "\n{\n";
    impl << "}\n";
    wxCrafter::WrapInIfBlock(GetIfBlock(), impl);
    return impl;
}

void ConnectDetails::SetFunctionNameAndSignature(const wxString& functionNameAndSignature)
{
    // In theory the supplied string should be sane. In practice it might instead be:
    //   an import from wxFB, entered by a user who might have typed any daft thing; or
    //   an import from XRCed (in which case it would've been empty had we not constructed a fake one)
    if (!functionNameAndSignature.empty()) {
        wxString sig = functionNameAndSignature.AfterFirst('(').BeforeFirst(')');
        if (sig.empty()) {
            MakeSignatureForName(functionNameAndSignature);
            return;
        }
        // If we reached here, there wasn't a problem
        m_functionNameAndSignature = functionNameAndSignature;
    }
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

EventsDatabase::~EventsDatabase() { Clear(); }

void EventsDatabase::Add(const ConnectDetails& ed)
{
    m_events.PushBack(ed.GetEventName(), ed);
    m_menuIdToName[ed.GetMenuItemId()] = ed.GetEventName();
}

void EventsDatabase::Add(const wxString& eventName, const wxString& className, const wxString& description)
{
    m_events.PushBack(eventName, ConnectDetails(eventName, className, description));
    m_menuIdToName[m_events.Item(eventName).GetMenuItemId()] = eventName;
}

bool EventsDatabase::Exists(int menuId) const { return m_menuIdToName.count(menuId) > 0; }

ConnectDetails EventsDatabase::Item(int menuId) const
{
    if (Exists(menuId)) {
        MapMenuIdToName_t::const_iterator iter = m_menuIdToName.find(menuId);
        return m_events.Item(iter->second);
    }
    return ConnectDetails();
}

void EventsDatabase::FillCommonEvents()
{
    ////////////////////////////////////////////////
    // Create the common events KB
    ////////////////////////////////////////////////
    Clear();

    // Key Events
    MapEvents_t commonEvents;
    commonEvents.PushBack(
        "wxEVT_KEY_DOWN",
        ConnectDetails(
            "wxEVT_KEY_DOWN", "wxKeyEvent", wxTRANSLATE("Process a wxEVT_KEY_DOWN event (any key has been pressed)")));
    commonEvents.PushBack(
        "wxEVT_KEY_UP",
        ConnectDetails(
            "wxEVT_KEY_UP", "wxKeyEvent", wxTRANSLATE("Process a wxEVT_KEY_UP event (any key has been released)")));
    commonEvents.PushBack(
        "wxEVT_CHAR", ConnectDetails("wxEVT_CHAR", "wxKeyEvent", wxTRANSLATE("Process a wxEVT_CHAR event")));

    // Menu
    commonEvents.PushBack(
        "wxEVT_CONTEXT_MENU",
        ConnectDetails(
            "wxEVT_CONTEXT_MENU",
            "wxContextMenuEvent",
            wxTRANSLATE("A right click (or other context menu command depending on platform) has been detected")));

    // Mouse Events
    commonEvents.PushBack(
        "wxEVT_LEFT_DOWN",
        ConnectDetails("wxEVT_LEFT_DOWN",
                       "wxMouseEvent",
                       wxTRANSLATE("Process a wxEVT_LEFT_DOWN event. The handler of this event should normally "
                                   "call event.Skip() to allow the default processing to take place as otherwise "
                                   "the window under mouse wouldn't get the focus.")));
    commonEvents.PushBack(
        "wxEVT_LEFT_UP",
        ConnectDetails("wxEVT_LEFT_UP", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_LEFT_UP event.")));
    commonEvents.PushBack(
        "wxEVT_LEFT_DCLICK",
        ConnectDetails("wxEVT_LEFT_DCLICK", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_LEFT_DCLICK event.")));
    commonEvents.PushBack(
        "wxEVT_MIDDLE_DOWN",
        ConnectDetails("wxEVT_MIDDLE_DOWN", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_MIDDLE_DOWN event")));
    commonEvents.PushBack(
        "wxEVT_MIDDLE_UP",
        ConnectDetails("wxEVT_MIDDLE_UP", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_MIDDLE_UP event")));
    commonEvents.PushBack(
        "wxEVT_MIDDLE_DCLICK",
        ConnectDetails("wxEVT_MIDDLE_DCLICK", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_MIDDLE_DCLICK event.")));
    commonEvents.PushBack(
        "wxEVT_RIGHT_DOWN",
        ConnectDetails("wxEVT_RIGHT_DOWN", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_RIGHT_DOWN event")));
    commonEvents.PushBack(
        "wxEVT_RIGHT_UP",
        ConnectDetails("wxEVT_RIGHT_UP", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_RIGHT_UP event")));
    commonEvents.PushBack(
        "wxEVT_RIGHT_DCLICK",
        ConnectDetails("wxEVT_RIGHT_DCLICK", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_RIGHT_DCLICK event")));
    commonEvents.PushBack(
        "wxEVT_MOTION", ConnectDetails("wxEVT_MOTION", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_MOTION event")));
    commonEvents.PushBack(
        "wxEVT_ENTER_WINDOW",
        ConnectDetails("wxEVT_ENTER_WINDOW", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_ENTER_WINDOW event")));
    commonEvents.PushBack(
        "wxEVT_LEAVE_WINDOW",
        ConnectDetails("wxEVT_LEAVE_WINDOW", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_LEAVE_WINDOW event.")));
    commonEvents.PushBack(
        "wxEVT_MOUSEWHEEL",
        ConnectDetails("wxEVT_MOUSEWHEEL", "wxMouseEvent", wxTRANSLATE("Process a wxEVT_MOUSEWHEEL event")));
    commonEvents.PushBack(
        "wxEVT_MOUSE_CAPTURE_LOST",
        ConnectDetails(
            "wxEVT_MOUSE_CAPTURE_LOST",
            "wxMouseCaptureLostEvent",
            wxTRANSLATE("A mouse capture lost event is sent to a window that had obtained mouse capture, which was "
                        "subsequently lost due to an \"external\" event (for example, when a dialog box is shown or "
                        "if another application captures the mouse)")));

    // Focus
    commonEvents.PushBack(
        "wxEVT_SET_FOCUS",
        ConnectDetails("wxEVT_SET_FOCUS", "wxFocusEvent", wxTRANSLATE("Process a wxEVT_SET_FOCUS event")));
    commonEvents.PushBack(
        "wxEVT_KILL_FOCUS",
        ConnectDetails("wxEVT_KILL_FOCUS", "wxFocusEvent", wxTRANSLATE("Process a wxEVT_KILL_FOCUS event")));
    commonEvents.PushBack(
        "wxEVT_CHILD_FOCUS",
        ConnectDetails("wxEVT_CHILD_FOCUS",
                       "wxChildFocusEvent",
                       wxTRANSLATE("A child focus event is sent to a (parent-)window when one of its child "
                                   "windows gains focus, so that the window could restore the focus back to "
                                   "its corresponding child if it loses it now and regains later. ")));

    // UI
    commonEvents.PushBack(
        "wxEVT_PAINT", ConnectDetails("wxEVT_PAINT", "wxPaintEvent", wxTRANSLATE("Process a wxEVT_PAINT event")));
    commonEvents.PushBack(
        "wxEVT_ERASE_BACKGROUND",
        ConnectDetails(
            "wxEVT_ERASE_BACKGROUND", "wxEraseEvent", wxTRANSLATE("Process a wxEVT_ERASE_BACKGROUND event.")));
    commonEvents.PushBack(
        "wxEVT_SIZE", ConnectDetails("wxEVT_SIZE", "wxSizeEvent", wxTRANSLATE("Process a wxEVT_SIZE event")));
    commonEvents.PushBack(
        "wxEVT_MOVE",
        ConnectDetails("wxEVT_MOVE",
                       "wxMoveEvent",
                       wxTRANSLATE("Process a wxEVT_MOVE event, which is generated when a window is moved.")));
    commonEvents.PushBack(
        "wxEVT_UPDATE_UI",
        ConnectDetails("wxEVT_UPDATE_UI", "wxUpdateUIEvent", wxTRANSLATE("Process a wxEVT_UPDATE_UI event")));

    // Misc
    commonEvents.PushBack(
        "wxEVT_IDLE", ConnectDetails("wxEVT_IDLE", "wxIdleEvent", wxTRANSLATE("Process a wxEVT_IDLE event")));

    // Copy the events - ordered.
    m_events.Clear();
    for (auto iter = commonEvents.MapBegin(); iter != commonEvents.MapEnd(); ++iter) {
        m_events.PushBack(iter->second->first, iter->second->second);
    }

    for (const auto& [_, cd] : m_events) {
        m_menuIdToName[cd.GetMenuItemId()] = cd.GetEventName();
    }
}

void EventsDatabase::Clear()
{
    m_events.Clear();
    m_menuIdToName.clear();
}
