#include "wxcSettingsDlg.h"

#include "wxc_settings.h"

#include <wx/app.h>

wxDEFINE_EVENT(wxEVT_WXC_LANGUAGE_CHANGED, wxCommandEvent);

wxcSettingsDlg::wxcSettingsDlg(wxWindow* parent, bool standAlone)
    : wxcSettingsDlgBase(parent)
    , m_useTabModeStart(wxcSettings::Get().HasFlag(wxcSettings::USE_TABBED_MODE))
    , m_languageStart(wxcSettings::Get().GetLanguage())
    , m_standAlone(standAlone)
{
    m_checkBoxFormatInheritedFiles->SetValue(wxcSettings::Get().HasFlag(wxcSettings::FORMAT_INHERITED_FILES));
    m_checkBoxKeepAllPossibleNames->SetValue(wxcSettings::Get().HasFlag(wxcSettings::DUPLICATE_KEEPS_ALL_NAMES));
    m_checkBoxKeepAllUsersetNames->SetValue(wxcSettings::Get().HasFlag(wxcSettings::DUPLICATE_KEEPS_USERSET_NAMES));
    m_checkBoxCopyEventhandlerToo->SetValue(wxcSettings::Get().HasFlag(wxcSettings::DUPLICATE_EVENTHANDLERS_TOO));
    m_checkBoxGenerateHFiles->SetValue(wxcSettings::Get().HasFlag(wxcSettings::PREFER_H_OVER_HPP));
    m_checkBoxUseTRay->SetValue(wxcSettings::Get().HasFlag(wxcSettings::EXIT_MINIMIZE_TO_TRAY));
    m_checkBoxGenerateBitmapsInBaseClassFile->SetValue(
        wxcSettings::Get().HasFlag(wxcSettings::BITMAPS_IN_BASE_CLASS_FILE));

    if (standAlone) {
        m_choiceLanguage->Set(wxcSettings::GetAvailableLanguages());
        m_choiceLanguage->SetStringSelection(wxcSettings::Get().GetLanguage());
    } else {
        m_staticBoxSizerLanguage->Show(false);
        m_checkBoxUseTRay->Set3StateValue(wxCheckBoxState::wxCHK_UNCHECKED);
        m_checkBoxUseTRay->Hide();
        staticBoxSizerGeneral->Show(false);
    }
}

void wxcSettingsDlg::OnOk(wxCommandEvent& event)
{
    wxcSettings::Get().EnableFlag(wxcSettings::FORMAT_INHERITED_FILES, m_checkBoxFormatInheritedFiles->IsChecked());
    wxcSettings::Get().EnableFlag(wxcSettings::DUPLICATE_KEEPS_ALL_NAMES, m_checkBoxKeepAllPossibleNames->IsChecked());
    wxcSettings::Get().EnableFlag(
        wxcSettings::DUPLICATE_KEEPS_USERSET_NAMES, m_checkBoxKeepAllUsersetNames->IsChecked());
    wxcSettings::Get().EnableFlag(wxcSettings::DUPLICATE_EVENTHANDLERS_TOO, m_checkBoxCopyEventhandlerToo->IsChecked());
    wxcSettings::Get().EnableFlag(wxcSettings::PREFER_H_OVER_HPP, m_checkBoxGenerateHFiles->IsChecked());
    wxcSettings::Get().EnableFlag(wxcSettings::EXIT_MINIMIZE_TO_TRAY, m_checkBoxUseTRay->IsChecked());
    wxcSettings::Get().EnableFlag(
        wxcSettings::BITMAPS_IN_BASE_CLASS_FILE, m_checkBoxGenerateBitmapsInBaseClassFile->IsChecked());
    if (m_standAlone) {
        wxcSettings::Get().SetLanguage(m_choiceLanguage->GetStringSelection());
    }
    wxcSettings::Get().Save();

    if (m_languageStart != wxcSettings::Get().GetLanguage()) {
        wxcSettings::Get().LoadTranslationsForSelectedLanguage();
        wxPostEvent(wxTheApp->GetTopWindow(), wxCommandEvent(wxEVT_WXC_LANGUAGE_CHANGED));
    }
    EndModal(wxID_OK);
}

bool wxcSettingsDlg::IsRestartRequired() const
{
    return m_useTabModeStart != wxcSettings::Get().HasFlag(wxcSettings::USE_TABBED_MODE);
}
