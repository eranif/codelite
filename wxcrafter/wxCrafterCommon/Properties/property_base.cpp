#include "property_base.h"

const wxEventType wxEVT_WXC_PROPERTY_CHANGED = ::wxNewEventType();

wxString PropertyTypeToString(PropertyeType type)
{
    switch (type) {
    case PT_BOOL:
        return wxT("bool");
    case PT_CHOICE:
        return wxT("choice");
    case PT_COLOR_PICKER:
        return wxT("colour");
    case PT_FILE_PICKER:
        return wxT("filePicker");
    case PT_FONT_PICKER:
        return wxT("font");
    case PT_MULTI_STRING_PICKER:
        return wxT("multi-string");
    case PT_STRING:
        return wxT("string");
    case PT_VIRTUAL_FOLDER_PICKER:
        return wxT("virtualFolderPicker");
    case PT_COMBOX:
        return wxT("winid");
    case PT_CATEGORY:
        return wxT("category");
    case PT_INT:
        return wxT("integer");
    case PT_COL_HEADER_FLAGS:
        return wxT("colHeaderFlags");
    case PT_BITMAP:
        return wxT("bitmapPicker");
    case PT_BITMAPTEXT_TABLE:
        return wxT("bitmapTextArray");
    }
    return wxEmptyString;
}

PropertyBase::PropertyBase(const wxString& tooltip)
    : m_tooltip(tooltip)
{
}

void PropertyBase::DoBaseSerialize(JSONItem& json) const { json.addProperty(wxT("m_label"), m_label); }

void PropertyBase::DoBaseUnSerialize(const JSONItem& json) { m_label = json.namedObject(wxT("m_label")).toString(); }

void PropertyBase::NotifyChanged()
{
    wxCommandEvent evt(wxEVT_WXC_PROPERTY_CHANGED);
    evt.SetEventObject(this);
    ProcessEvent(evt);
}
