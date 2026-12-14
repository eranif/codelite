#include "events_table_list_view.h"

#include "EventsEditorDlg.h"
#include "event_notifier.h"

namespace
{
wxString PLACE_HOLDER = "";
constexpr auto EVENT_HANDLERS_CATEGORY = "eventHandlers";

wxBorder GetControlBorder()
{
#if wxVERSION_NUMBER >= 3300 && defined(__WXMSW__)
    return wxSystemSettings::GetAppearance().IsDark() ? wxBORDER_SIMPLE : wxBORDER_DEFAULT;
#else
    return wxBORDER_DEFAULT;
#endif
}
}

wxDECLARE_EVENT(wxEVT_EVENTS_PROPERTIES_UPDATED, wxCommandEvent);

EventsTableListView::EventsTableListView(wxWindow* parent)
    : wxPropertyGridManager(
          parent,
          wxID_ANY,
          wxDefaultPosition,
          wxDefaultSize,
          wxPG_SPLITTER_AUTO_CENTER | wxPG_BOLD_MODIFIED | wxPG_DESCRIPTION | GetControlBorder())
{
    Connect(wxEVT_PG_CHANGED, wxPropertyGridEventHandler(EventsTableListView::OnPropertyChanged), nullptr, this);
}

EventsTableListView::~EventsTableListView()
{
    Disconnect(wxEVT_PG_CHANGED, wxPropertyGridEventHandler(EventsTableListView::OnPropertyChanged), nullptr, this);
}

void EventsTableListView::Retranslate()
{
    auto* grid = GetGrid();
    if (auto* category = grid->GetPropertyByName(EVENT_HANDLERS_CATEGORY)) {
        grid->SetPropertyLabel(category, _("Event Handlers"));
        grid->Refresh();
    }
}

void EventsTableListView::Construct(EventsEditorPane* dlg, wxcWidget* control, const EventsDatabase& events)
{
    wxPropertyGrid* grid = GetGrid();
    grid->Append(new wxPropertyCategory(_("Event Handlers"), EVENT_HANDLERS_CATEGORY));

    m_dlg = dlg;
    m_eventsDb = &events;
    CHECK_POINTER(control);
    m_control = control;

    for (const auto& [_, cd] : events.GetEvents()) {
        wxString eventName = cd.GetEventName();
        eventName.Trim().Trim(false);
        if (eventName.IsEmpty())
            continue;

        // Check to see if this event has a user defined function
        wxString fooname;
        if (control->HasEvent(eventName)) {
            fooname = control->GetEvent(eventName).GetFunctionNameAndSignature();
        } else if (!cd.GetFunctionNameAndSignature().empty()) {
            // A few events (well, just 1 atm) come with a default function
            fooname = cd.GetFunctionNameAndSignature();
        } else {
            fooname = PLACE_HOLDER;
        }

        fooname = fooname.BeforeFirst(wxT('('));
        wxPGProperty* prop = grid->Append(new wxStringProperty(eventName, wxPG_LABEL, fooname));
        SetDescription("", ""); // SetHelpString("") doesn't seem to clear any stale description, so clear it first
        prop->SetHelpString(cd.GetDescription());
    }
}

void EventsTableListView::Save()
{
    wxPropertyGrid* grid = GetGrid();

    wxPropertyGridIterator it;
    for (it = grid->GetIterator(); !it.AtEnd(); it++) {
        wxPGProperty* p = *it;
        wxString event = p->GetLabel();
        wxString func = p->GetValueAsString();

        func.Trim().Trim(false);

        // If the handler is empty delete the event
        if (func.IsEmpty() || func == PLACE_HOLDER) {
            m_control->RemoveEvent(event);

        } else if (m_eventsDb) {
            ConnectDetails cd = m_eventsDb->GetEvents().Item(event);
            cd.MakeSignatureForName(func);
            // insert or update
            m_control->AddEvent(cd);
        }

        // Out of politeness, tell our control; it might even be interested e.g. dropdown tools
        wxCommandEvent evt(wxEVT_EVENTS_PROPERTIES_UPDATED);
        evt.SetString(event);
        EventNotifier::Get()->AddPendingEvent(evt);
    }
}

void EventsTableListView::OnPropertyChanged(wxPropertyGridEvent& e) { e.Skip(); }
