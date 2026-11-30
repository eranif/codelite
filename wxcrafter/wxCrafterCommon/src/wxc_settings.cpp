#include "wxc_settings.h"

#include "file_logger.h"
#include "json_utils.h"
#include "wxgui_helpers.h"

#include <wx/filename.h>

wxcSettings::wxcSettings()
{
    if (auto* translations = wxTranslations::Get()) {
        m_language = translations->GetBestTranslation("codelite");
    }
    if (m_language.empty()) {
        m_language = "en";
    }
    Load();
}

/*static*/ wxcSettings& wxcSettings::Get()
{
    static wxcSettings _settings;
    return _settings;
}

/*static*/ wxArrayString wxcSettings::GetAvailableLanguages()
{
    wxArrayString languages;
    if (auto* translations = wxTranslations::Get()) {
        languages = translations->GetAvailableTranslations(wxT("codelite"));
    }
    languages.Insert("en", 0);
    return languages;
}

void wxcSettings::LoadTranslationsForSelectedLanguage()
{
    auto translations = std::make_unique<wxTranslations>();
    // Language should be set before to add catalogs
    clDEBUG() << "Set language to" << m_language;
    translations->SetLanguage(m_language);
    if (!translations->AddStdCatalog()) {
        clWARNING() << "Cannot find standard wx catalog";
    }
    if (translations->AddCatalog("codelite")) {
        clDEBUG() << "wxCrafter catalog found";
    } else {
        clWARNING() << "Cannot find wxCrafter catalog";
    }
    wxTranslations::Set(translations.release());
}

void wxcSettings::Load()
{
    wxFileName fn(wxCrafter::GetConfigFile());
    JSON root(fn);
    if (root.isOk()) {
        m_flags = root.toElement().namedObject("m_annoyDialogs").toInt(m_flags);
        m_flags &= ~USE_TABBED_MODE;
        m_sashPosition = root.toElement().namedObject("m_designerSashPx").toInt(-1);
        m_secondarySashPos = root.toElement().namedObject("m_secondarySashPos").toInt(-1);
        m_treeviewSashPos = root.toElement().namedObject("m_treeviewSashPx").toInt(-1);
        m_mainFrameSashPos = root.toElement().namedObject("m_mainFrameSashPx").toInt(-1);
        m_frameRect.x = root.toElement().namedObject("m_frameX").toInt(-1);
        m_frameRect.y = root.toElement().namedObject("m_frameY").toInt(-1);
        m_frameRect.width = root.toElement().namedObject("m_frameWidth").toInt(-1);
        m_frameRect.height = root.toElement().namedObject("m_frameHeight").toInt(-1);
        m_language = root.toElement().namedObject("language").toString(m_language);
        m_history = root.toElement().namedObject("recentFiles").toArrayString();

        JSONItem arr = root.toElement().namedObject("m_templateClasses");
        m_templateClasses.clear();
        for (int i = 0; i < arr.arraySize(); ++i) {
            CustomControlTemplate templateControl;
            templateControl.FromJSON(arr.arrayItem(i));
            templateControl.SetControlId(::wxNewEventType());
            m_templateClasses.insert(std::make_pair(templateControl.GetClassName(), templateControl));
        }
    }
}

void wxcSettings::Save()
{
    wxFileName fn(wxCrafter::GetConfigFile());

    JSON root(JsonType::Object);
    m_flags &= ~USE_TABBED_MODE;
    root.toElement().addProperty("m_annoyDialogs", (int)m_flags);
    root.toElement().addProperty("m_designerSashPx", m_sashPosition);
    root.toElement().addProperty("m_secondarySashPos", m_secondarySashPos);
    root.toElement().addProperty("m_treeviewSashPx", m_treeviewSashPos);
    root.toElement().addProperty("m_mainFrameSashPx", m_mainFrameSashPos);
    root.toElement().addProperty("m_frameX", m_frameRect.x);
    root.toElement().addProperty("m_frameY", m_frameRect.y);
    root.toElement().addProperty("m_frameWidth", m_frameRect.width);
    root.toElement().addProperty("m_frameHeight", m_frameRect.height);
    root.toElement().addProperty("recentFiles", m_history);
    root.toElement().addProperty("language", m_language);

    JSONItem arr = JSONItem::createArray();

    for (const auto& p : m_templateClasses) {
        arr.arrayAppend(p.second.ToJSON());
    }
    root.toElement().addProperty("m_templateClasses", arr);
    root.save(fn);
}

void wxcSettings::RegisterCustomControl(CustomControlTemplate& cct)
{
    CustomControlTemplateMap_t::iterator iter = m_templateClasses.find(cct.GetClassName());
    if (iter != m_templateClasses.end()) {
        m_templateClasses.erase(iter);
    }
    cct.SetControlId(::wxNewEventType());
    m_templateClasses.insert(std::make_pair(cct.GetClassName(), cct));
}

CustomControlTemplate wxcSettings::FindByControlId(int controlId) const
{
    for (const auto& p : m_templateClasses) {
        if (p.second.GetControlId() == controlId) {
            return p.second;
        }
    }
    return CustomControlTemplate();
}

CustomControlTemplate wxcSettings::FindByControlName(const wxString& name) const
{
    CustomControlTemplateMap_t::const_iterator iter = m_templateClasses.find(name);
    if (iter == m_templateClasses.end()) {
        return CustomControlTemplate();
    }
    return iter->second;
}

void wxcSettings::DeleteCustomControl(const wxString& name)
{
    CustomControlTemplateMap_t::iterator iter = m_templateClasses.find(name);
    if (iter == m_templateClasses.end()) {
        return;
    }

    m_templateClasses.erase(iter);
}

void wxcSettings::MergeCustomControl(const JSONItem& arr)
{
    for (int i = 0; i < arr.arraySize(); ++i) {
        CustomControlTemplate templateControl;
        templateControl.FromJSON(arr.arrayItem(i));
        templateControl.SetControlId(::wxNewEventType());

        if (m_templateClasses.count(templateControl.GetClassName())) {
            // an instance with this name already exists, replace it
            m_templateClasses.erase(templateControl.GetClassName());
        }
        m_templateClasses.insert(std::make_pair(templateControl.GetClassName(), templateControl));
    }

    // Apply the changes
    Save();
}

JSONItem wxcSettings::GetCustomControlsAsJSON(const wxArrayString& controls) const
{
    JSONItem arr = JSONItem::createArray();
    for (const auto& p : m_templateClasses) {
        if (controls.Index(p.first) != wxNOT_FOUND) {
            arr.arrayAppend(p.second.ToJSON());
        }
    }
    return arr;
}

// ----------------------------------------------------------------------
// CustomControlTemplate
// ----------------------------------------------------------------------

CustomControlTemplate::CustomControlTemplate()
    : m_controlId(wxNOT_FOUND)
{
}

void CustomControlTemplate::FromJSON(const JSONItem& json)
{
    m_includeFile = json.namedObject("m_includeFile").toString();
    m_allocationLine = json.namedObject("m_allocationLine").toString();
    m_className = json.namedObject("m_className").toString();
    m_xrcPreviewClass = json.namedObject("m_xrcPreviewClass").toString();
    m_events = json.namedObject("m_events").toStringMap();
}

JSONItem CustomControlTemplate::ToJSON() const
{
    return nlohmann::json{{"m_includeFile", m_includeFile.ToStdString(wxConvUTF8)},
                          {"m_allocationLine", m_allocationLine.ToStdString(wxConvUTF8)},
                          {"m_className", m_className.ToStdString(wxConvUTF8)},
                          {"m_xrcPreviewClass", m_xrcPreviewClass.ToStdString(wxConvUTF8)},
                          {"m_events", JsonUtils::ToJson(m_events)}};
}
