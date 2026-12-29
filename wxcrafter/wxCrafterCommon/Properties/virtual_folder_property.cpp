#include "virtual_folder_property.h"

VirtualFolderProperty::VirtualFolderProperty(const wxString& label, const wxString& path, const wxString& tooltip)
    : PropertyBase(tooltip)
{
    SetLabel(label);
    SetValue(path);
}

wxString VirtualFolderProperty::GetValue() const { return m_path; }

JSONItem VirtualFolderProperty::Serialize() const
{
    JSONItem json = JSONItem::createObject();
    DoBaseSerialize(json);
    json.addProperty(wxT("m_path"), m_path);
    return json;
}

void VirtualFolderProperty::SetValue(const wxString& value) { m_path = value; }

void VirtualFolderProperty::UnSerialize(const JSONItem& json)
{
    DoBaseUnSerialize(json);
    m_path = json.namedObject(wxT("m_path")).toString();
}
