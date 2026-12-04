#include "ColoursAndFontsManager.h"

#include "DefaultLexerJSON.cpp"
#include "FontUtils.hpp"
#include "JSON.h"
#include "StringUtils.h"
#include "ThemeImporters/ThemeImporterManager.hpp"
#include "attribute_style.h"
#include "cl_config.h"
#include "cl_standard_paths.h"
#include "codelite_events.h"
#include "event_notifier.h"
#include "file_logger.h"
#include "fileextmanager.h"
#include "fileutils.h"
#include "lexer_configuration.h"
#include "macros.h"

#include <algorithm>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/settings.h>
#include <wx/tokenzr.h>
#include <wx/xrc/xmlres.h>

// Upgrade macros
namespace
{
constexpr const char* LEXERS_VERSION_STRING = "LexersVersion";
constexpr int LEXERS_VERSION = 11;
/// The stamp (size + modification time) of the install lexers.json that was last merged into the user's copy
constexpr const char* LEXERS_INSTALL_STAMP_STRING = "LexersInstallStamp";

/// A stamp that changes when the file changes (a new install or a rebuild). Empty if the file does not exist
wxString GetFileStamp(const wxFileName& path)
{
    if (!path.FileExists()) {
        return wxEmptyString;
    }
    wxString stamp;
    stamp << path.GetSize().ToString() << ":" << static_cast<long long>(FileUtils::GetFileModificationTime(path));
    return stamp;
}
} // namespace

wxDEFINE_EVENT(wxEVT_UPGRADE_LEXERS_START, clCommandEvent);
wxDEFINE_EVENT(wxEVT_UPGRADE_LEXERS_END, clCommandEvent);
wxDEFINE_EVENT(wxEVT_UPGRADE_LEXERS_PROGRESS, clCommandEvent);

namespace
{
// CMake keywords
const std::vector<wxString> CMAKE_KEYWORDS = {
    "add_compile_definitions",
    "add_compile_options",
    "add_custom_command",
    "add_custom_target",
    "add_definitions",
    "add_dependencies",
    "add_executable",
    "add_library",
    "add_link_options",
    "add_subdirectory",
    "add_test",
    "aux_source_directory",
    "block",
    "break",
    "build_command",
    "build_name",
    "cmake_file_api",
    "cmake_host_system_information",
    "cmake_language",
    "cmake_minimum_required",
    "cmake_parse_arguments",
    "cmake_path",
    "cmake_policy",
    "configure_file",
    "continue",
    "create_test_sourcelist",
    "ctest_build",
    "ctest_configure",
    "ctest_coverage",
    "ctest_empty_binary_directory",
    "ctest_memcheck",
    "ctest_read_custom_files",
    "ctest_run_script",
    "ctest_sleep",
    "ctest_start",
    "ctest_submit",
    "ctest_test",
    "ctest_update",
    "ctest_upload",
    "define_property",
    "else",
    "elseif",
    "enable_language",
    "enable_testing",
    "endblock",
    "endforeach",
    "endfunction",
    "endif",
    "endmacro",
    "endwhile",
    "exec_program",
    "execute_process",
    "export",
    "export_library_dependencies",
    "file",
    "find_file",
    "find_library",
    "find_package",
    "find_path",
    "find_program",
    "fltk_wrap_ui",
    "foreach",
    "function",
    "get_cmake_property",
    "get_directory_property",
    "get_filename_component",
    "get_property",
    "get_source_file_property",
    "get_target_property",
    "get_test_property",
    "if",
    "include",
    "include_directories",
    "include_external_msproject",
    "include_guard",
    "include_regular_expression",
    "install",
    "install_files",
    "install_programs",
    "install_targets",
    "link_directories",
    "link_libraries",
    "list",
    "load_cache",
    "load_command",
    "macro",
    "make_directory",
    "mark_as_advanced",
    "math",
    "message",
    "option",
    "output_required_files",
    "project",
    "qt_wrap_cpp",
    "qt_wrap_ui",
    "remove",
    "remove_definitions",
    "return",
    "separate_arguments",
    "set",
    "set_directory_properties",
    "set_property",
    "set_source_files_properties",
    "set_target_properties",
    "set_tests_properties",
    "site_name",
    "source_group",
    "string",
    "subdir_depends",
    "subdirs",
    "target_compile_definitions",
    "target_compile_features",
    "target_compile_options",
    "target_include_directories",
    "target_link_directories",
    "target_link_libraries",
    "target_link_options",
    "target_precompile_headers",
    "target_sources",
    "try_compile",
    "try_run",
    "unset",
    "use_mangled_mesa",
    "utility_source",
    "variable_requires",
    "variable_watch",
    "while",
    "write_file",
};

wxString DEFAULT_THEME = "Atom One-Dark";

namespace
{
const wxString kDefaultDarkTheme = "Atom One-Dark";
const wxString kDefaultLightTheme = "Atom One Light";
} // namespace

void AddLexerKeywords(LexerConf::Ptr_t lexer, int setIndex, const std::vector<wxString>& words)
{
    wxString curwords = lexer->GetKeyWords(setIndex);
    wxArrayString arrWords = ::wxStringTokenize(curwords, " ", wxTOKEN_STRTOK);
    // use std::set to make sure that the elements are sorted
    std::set<wxString> uniqueSet;
    for (size_t i = 0; i < arrWords.size(); ++i) {
        uniqueSet.insert(arrWords.Item(i));
    }

    // add the new words
    for (const wxString& new_word : words) {
        uniqueSet.insert(new_word);
    }

    // serialise them back to space delimited string
    curwords.clear();
    for (const auto& word : uniqueSet) {
        curwords << word << " ";
    }
    lexer->SetKeyWords(curwords, setIndex);
}

void AddFileExtension(LexerConf::Ptr_t lexer, const wxString& extension)
{
    wxString spec = lexer->GetFileSpec();
    auto extensions = ::wxStringTokenize(spec, ";,", wxTOKEN_STRTOK);
    std::set<wxString> S{extensions.begin(), extensions.end()};
    if (!S.insert(extension).second) {
        // Already exists
        return;
    }

    wxString as_str = StringUtils::Join(S, ";");
    lexer->SetFileSpec(as_str);
}

void RemoveFileExtension(LexerConf::Ptr_t lexer, const wxString& extension)
{
    wxString spec = lexer->GetFileSpec();
    wxString as_str;
    auto extensions = ::wxStringTokenize(spec, ";,", wxTOKEN_STRTOK);
    int where = extensions.Index(extension);

    if (where == wxNOT_FOUND) {
        return;
    }

    extensions.RemoveAt(where);
    as_str = ::wxJoin(extensions, ';');
    lexer->SetFileSpec(as_str);
}
} // namespace

class clCommandEvent;
ColoursAndFontsManager::ColoursAndFontsManager()
    : m_initialized(false)
{
    JSON json(DefaultLexerJSON);
    m_defaultLexer = std::make_shared<LexerConf>();
    m_defaultLexer->FromJSON(json.toElement());

    m_lexersVersion = clConfig::Get().Read(LEXERS_VERSION_STRING, LEXERS_UPGRADE_LINENUM_DEFAULT_COLOURS);
    EventNotifier::Get()->Bind(wxEVT_INFO_BAR_BUTTON, &ColoursAndFontsManager::OnAdjustTheme, this);
}

ColoursAndFontsManager::~ColoursAndFontsManager()
{
    clConfig::Get().Write(LEXERS_VERSION_STRING, LEXERS_VERSION);
    EventNotifier::Get()->Unbind(wxEVT_INFO_BAR_BUTTON, &ColoursAndFontsManager::OnAdjustTheme, this);
}

ColoursAndFontsManager& ColoursAndFontsManager::Get()
{
    static ColoursAndFontsManager s_theManager;
    return s_theManager;
}

void ColoursAndFontsManager::Load()
{
    if (m_initialized)
        return;
    m_lexersMap.clear();
    m_initialized = true;
    m_globalTheme = DEFAULT_THEME;

    // Load the global settings
    if (GetConfigFile().FileExists()) {
        JSON root(GetConfigFile());
        if (root.isOk()) {
            m_globalTheme = root.toElement().namedObject("m_globalTheme").toString("Atom One-Dark");
        }
    }

    // read the global font property
    m_globalFont = clConfig::Get().Read("GlobalThemeFont", FontUtils::GetDefaultMonospacedFont());

    // Load the lexers from the old format (json)
    LoadLexersFromJSON();
}

wxArrayString ColoursAndFontsManager::GetAvailableThemesForLexer(const wxString& lexerName) const
{
    const wxString lowerCaseName = lexerName.Lower();
    if (m_lexersMap.count(lowerCaseName) == 0) {
        return {};
    }

    const ColoursAndFontsManager::Vec_t& lexers = m_lexersMap.find(lowerCaseName)->second;

    wxArrayString themes;
    themes.reserve(lexers.size());

    for (size_t i = 0; i < lexers.size(); ++i) {
        themes.Add(lexers[i]->GetThemeName());
    }

    // sort the list
    themes.Sort();
    return themes;
}

LexerConf::Ptr_t ColoursAndFontsManager::GetDefaultThemeForLexer(const wxString& lexerName, bool forDark) const
{
    return GetLexer(lexerName, forDark ? kDefaultDarkTheme : kDefaultLightTheme);
}

LexerConf::Ptr_t ColoursAndFontsManager::GetLexer(const wxString& lexerName, const wxString& theme) const
{
    auto iter = m_lexersMap.find(lexerName.Lower());
    if (iter == m_lexersMap.end()) {
        clWARNING() << "No lexer available for:" << lexerName << endl;
        clWARNING() << "Using default lexer:" << m_defaultLexer->GetName() << endl;
        return m_defaultLexer;
    }

    // Locate the requested theme
    LexerConf::Ptr_t firstLexer(nullptr);
    LexerConf::Ptr_t defaultLexer(nullptr);
    LexerConf::Ptr_t defaultDarkLexer(nullptr);
    LexerConf::Ptr_t defaultLightLexer(nullptr);

    // assume that the text theme is always up to date and exist
    // based on that information, extract the active theme
    auto textThemeIter = m_lexersMap.find("text");
    LexerConf::Ptr_t defaultTextLexer(nullptr);
    for (auto textTheme : textThemeIter->second) {
        if (textTheme->IsActive()) {
            defaultTextLexer = textTheme;
        }
    }

    if (theme.empty()) {
        // return the active theme
        auto& allLexers = iter->second;
        for (auto lexer : allLexers) {

            if (!firstLexer) {
                firstLexer = lexer;
            }
            if (!defaultLexer && lexer->GetThemeName() == DEFAULT_THEME) {
                defaultLexer = lexer;
            }
            if (!defaultDarkLexer && lexer->IsDark()) {
                defaultDarkLexer = lexer;
            }
            if (!defaultLightLexer && !lexer->IsDark()) {
                defaultLightLexer = lexer;
            }
            if (lexer->IsActive()) {
                return lexer;
            }
        }

        //
        // No match, we use this logic to determine the best lexer:
        //
        if (defaultDarkLexer && defaultTextLexer && defaultTextLexer->IsDark()) {
            // return the first dark lexer for this language
            return defaultDarkLexer;
        } else if (defaultLightLexer && defaultTextLexer && !defaultTextLexer->IsDark()) {
            // return the first light lexer for this language
            return defaultLightLexer;
        } else if (defaultLexer) {
            // return the lexer that matches the DEFAULT_THEME theme
            return defaultLexer;
        } else if (firstLexer) {
            // return the first one that we found
            return firstLexer;
        } else {
            // no lexers for this language, return the default lexer (which always exist)
            return m_defaultLexer;
        }

    } else {
        const ColoursAndFontsManager::Vec_t& lexers = iter->second;
        LexerConf::Ptr_t themeDefaultLexer = nullptr;
        for (size_t i = 0; i < lexers.size(); ++i) {
            if (lexers[i]->GetThemeName() == DEFAULT_THEME) {
                themeDefaultLexer = lexers[i];
            }
            if (lexers[i]->GetThemeName() == theme) {
                return lexers[i];
            }
        }
        // We failed to find the requested theme for this language. If we have a DEFAULT_THEME
        // lexer, return it, else use the minimal lexer ("m_defaultLexer")
        return (themeDefaultLexer ? themeDefaultLexer : m_defaultLexer);
    }
}

void ColoursAndFontsManager::Save(const wxFileName& lexer_json)
{
    bool for_export = lexer_json.IsOk();
    JSON root(JsonType::Array);
    JSONItem element = root.toElement();
    for (const auto& [_, lexers] : m_lexersMap) {
        for (const auto& lexer : lexers) {
            element.arrayAppend(lexer->ToJSON(for_export));
        }
    }

    wxFileName output_file = lexer_json;
    if (!output_file.IsOk()) {
        output_file = wxFileName(clStandardPaths::Get().GetUserDataDir(), "lexers.json");
        output_file.AppendDir("lexers");
    }
    output_file.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);

    root.save(output_file);
    // store the global font as well
    if (m_globalFont.IsOk()) {
        clConfig::Get().Write("GlobalThemeFont", m_globalFont);
    }
    SaveGlobalSettings();

    clCommandEvent event(wxEVT_CMD_COLOURS_FONTS_UPDATED);
    EventNotifier::Get()->AddPendingEvent(event);
}

wxArrayString ColoursAndFontsManager::GetAllLexersNames() const
{
    wxArrayString names;
    for (size_t i = 0; i < m_allLexers.size(); ++i) {
        LexerConf::Ptr_t lexer = m_allLexers.at(i);
        if (names.Index(lexer->GetName()) == wxNOT_FOUND) {
            names.Add(lexer->GetName());
        }
    }
    names.Sort();
    return names;
}

std::optional<LexerConf::Ptr_t> ColoursAndFontsManager::GetLexerForFileType(FileExtManager::FileType file_type) const
{
    switch (file_type) {
    case FileExtManager::TypeShellScript:
        return GetLexer("script");
    case FileExtManager::TypeJS:
    case FileExtManager::TypeTypeScript:
        return GetLexer("javascript");
    case FileExtManager::TypePhp:
        return GetLexer("php");
    case FileExtManager::TypeSourceCpp:
        return GetLexer("c++");
    case FileExtManager::TypeXml:
        return GetLexer("xml");
    case FileExtManager::TypePython:
        return GetLexer("python");
    case FileExtManager::TypePerl:
        return GetLexer("perl");
    case FileExtManager::TypeRuby:
        return GetLexer("ruby");
    case FileExtManager::TypeRust:
        return GetLexer("rust");
    case FileExtManager::TypeJava:
        return GetLexer("java");
    case FileExtManager::TypeMarkdown:
        return GetLexer("makrdown");
    case FileExtManager::TypeWorkspaceDocker:
    case FileExtManager::TypeWorkspaceFileSystem:
    case FileExtManager::TypeWorkspacePHP:
    case FileExtManager::TypeWxCrafter:
    case FileExtManager::TypeJSON:
        return GetLexer("json");
    default:
        return std::nullopt;
    }
}

LexerConf::Ptr_t ColoursAndFontsManager::GetLexerForFile(const wxString& filename) const
{
    if (filename.IsEmpty())
        return GetLexer("text");

    wxFileName fnFileName(filename);
    wxString fileNameLowercase = fnFileName.GetFullName();
    fileNameLowercase.MakeLower();

    LexerConf::Ptr_t defaultLexer = nullptr;
    LexerConf::Ptr_t firstLexer = nullptr;
    LexerConf::Ptr_t firstLexerForTheme = nullptr;

    // try and find a match for the current theme
    const wxString& theme_name = GetGlobalTheme();

    // Get list of all lexers - without the "text" lexer
    ColoursAndFontsManager::Vec_t allLexersNoText;
    allLexersNoText.reserve(m_allLexers.size());

    for (auto lexer : m_allLexers) {
        if (lexer->GetName() != "text") {
            allLexersNoText.push_back(lexer);
        }
    }

    // Scan the list of lexers, locate the active lexer for it and return it
    for (auto lexer : allLexersNoText) {
        wxString fileMask = lexer->GetFileSpec();
        if (FileUtils::WildMatch(fileMask, filename)) {
            if (lexer->IsActive()) {
                return lexer;

            } else if (!firstLexer) {
                firstLexer = lexer;

            } else if (!defaultLexer && lexer->GetThemeName() == DEFAULT_THEME) {
                defaultLexer = lexer;
            }

            // try to find a theme that matches the current one
            if (!firstLexerForTheme && lexer->GetThemeName() == theme_name) {
                firstLexerForTheme = lexer;
            }
        }
    }

    // If we got here, it means that we could not find an active lexer that matches
    // the file mask. However, if we did find a "firstLexer" it means
    // that we do have a lexer that matches the file extension, its just that it is not
    // set as active
    if (firstLexerForTheme) {
        return firstLexerForTheme;
    } else if (firstLexer) {
        return firstLexer;
    }

    // Try this:
    // Use the FileExtManager to get the file type by examining its content
    LexerConf::Ptr_t lexerByContent; // Null by default
    FileExtManager::FileType fileType = FileExtManager::TypeOther;
    if (!FileExtManager::AutoDetectByContent(filename, fileType)) {
        fileType = FileExtManager::GetType(filename);
    }

    if (fileType != FileExtManager::TypeOther) {
        auto l = GetLexerForFileType(fileType);
        if (l.has_value()) {
            lexerByContent = l.value();
        }
    }

    // If we managed to find a lexer by content, use it
    if (lexerByContent)
        return lexerByContent;

    // If we reached here, it means we could not locate an active lexer for this file type
    if (defaultLexer) {
        return defaultLexer;

    } else if (firstLexer) {
        return firstLexer;

    } else {
        // Return the "Text" lexer
        return GetLexer("text");
    }
}

void ColoursAndFontsManager::Reload()
{
    Clear();
    Load();
}

void ColoursAndFontsManager::Clear()
{
    m_allLexers.clear();
    m_lexersMap.clear();
    m_initialized = false;
}

void ColoursAndFontsManager::SetActiveTheme(const wxString& lexerName, const wxString& themeName)
{
    wxArrayString themes = GetAvailableThemesForLexer(lexerName);
    for (size_t i = 0; i < themes.GetCount(); ++i) {
        LexerConf::Ptr_t lexer = GetLexer(lexerName, themes.Item(i));
        if (lexer && lexer->GetName() == lexerName) {
            lexer->SetIsActive(lexer->GetThemeName() == themeName);
        }
    }
}

wxFileName ColoursAndFontsManager::GetConfigFile() const
{
    wxFileName fnSettings(clStandardPaths::Get().GetUserDataDir(), "ColoursAndFonts.conf");
    fnSettings.AppendDir("config");
    return fnSettings;
}

void ColoursAndFontsManager::SaveGlobalSettings(bool notify)
{
    // save the global settings
    JSON root(JsonType::Object);
    root.toElement().addProperty("m_globalTheme", m_globalTheme);
    wxFileName fnSettings = GetConfigFile();
    root.save(fnSettings.GetFullPath());

    if (notify) {
        wxCommandEvent evtThemeChanged(wxEVT_CL_THEME_CHANGED);
        EventNotifier::Get()->AddPendingEvent(evtThemeChanged);
    }
}

LexerConf::Ptr_t
ColoursAndFontsManager::CopyTheme(const wxString& lexerName, const wxString& themeName, const wxString& sourceTheme)
{
    LexerConf::Ptr_t sourceLexer = GetLexer(lexerName, sourceTheme);
    CHECK_PTR_RET_NULL(sourceLexer);

    JSONItem json = sourceLexer->ToJSON();
    LexerConf::Ptr_t newLexer(new LexerConf());
    newLexer->FromJSON(json);

    // Update the theme name
    newLexer->SetThemeName(themeName);

    // Add it
    return DoAddLexer(newLexer->ToJSON());
}

void ColoursAndFontsManager::RestoreDefaults()
{
    wxFont font = GetGlobalFont();
    wxString globalTheme = GetGlobalTheme();

    wxFileName fnInstallLexers(clStandardPaths::Get().GetDataDir(), "lexers.json");
    fnInstallLexers.AppendDir("lexers");

    if (!fnInstallLexers.FileExists()) {
        clWARNING() << "Could not locate default lexers JSON file. A broken installation?" << endl;

    } else {
        wxLogNull noLog;
        wxFileName fnLexersJSON(clStandardPaths::Get().GetUserLexersDir(), "lexers.json");
        if (fnLexersJSON.Exists()) {
            clINFO() << "Deleting user setting file:" << fnLexersJSON.GetFullPath() << endl;
            clRemoveFile(fnLexersJSON.GetFullPath());
        }

        bool result = ::wxCopyFile(fnInstallLexers.GetFullPath(), fnLexersJSON.GetFullPath(), true);
        if (result) {
            clINFO() << "Successfully copied:" << fnInstallLexers << "->" << fnLexersJSON << endl;
        } else {
            clERROR() << "Error occurred when copying" << fnInstallLexers << "->" << fnLexersJSON << endl;
        }
    }

    // Now, we simply reload the settings
    Reload();

    SetGlobalFont(font);
    SetGlobalTheme(globalTheme);
}

wxString ColoursAndFontsManager::ImportEclipseTheme(const wxString& theme_file)
{
    if (!theme_file.IsEmpty()) {
        ThemeImporterManager importer;
        return importer.Import(theme_file);
    }
    return wxEmptyString;
}

bool ColoursAndFontsManager::IsBackupRequired() const
{
    wxFileName fnUserLexers(clStandardPaths::Get().GetUserDataDir(), "lexers.json");
    fnUserLexers.AppendDir("lexers");
    return (m_lexersVersion < 7) && fnUserLexers.FileExists();
}

void ColoursAndFontsManager::BackupUserOldJsonFileIfNeeded()
{
    if (IsBackupRequired()) {
        wxFileName fnUserLexers(clStandardPaths::Get().GetUserDataDir(), "lexers.json");
        fnUserLexers.AppendDir("lexers");
        wxString user_settings = fnUserLexers.GetFullPath();
        fnUserLexers.SetFullName("lexers.json.orig");
        clSYSTEM() << "User's lexers.json file is too old, loading default settings" << endl;
        ::wxRenameFile(user_settings, fnUserLexers.GetFullPath());

        // now: update the version number
        m_lexersVersion = LEXERS_VERSION;
        m_globalTheme = DEFAULT_THEME;
        SaveGlobalSettings(false);
    }
}

void ColoursAndFontsManager::LoadLexersFromFile()
{
    // User lexers
    BackupUserOldJsonFileIfNeeded();

    // user lexers
    wxFileName fnUserLexers(clStandardPaths::Get().GetUserDataDir(), "lexers.json");
    fnUserLexers.AppendDir("lexers");

    // installation lexers
    wxFileName fnInstallLexers(clStandardPaths::Get().GetDataDir(), "lexers.json");
    fnInstallLexers.AppendDir("lexers");

    m_allLexers.clear();
    m_lexersMap.clear();

    clINFO() << "Loading lexers. System file:" << fnInstallLexers << endl;
    clINFO() << "Loading lexers. Local file:" << fnUserLexers << endl;

    bool loadedInstallLexers = false;
    if (m_lexersVersion < LEXERS_VERSION || !fnUserLexers.FileExists()) {
        clINFO() << "Loading default lexers. CodeLite expected version:" << LEXERS_VERSION
                 << ". Current version found in configuration file:" << m_lexersVersion << endl;
        // The loaded version from the configuration file is less than the compiled version
        // merge the lexers (or the user file does not exist)
        LoadJSON(fnInstallLexers);
        Save();
        loadedInstallLexers = true;
    }

    // Load the user settings
    if (fnUserLexers.FileExists()) {
        // Any duplicate lexer found here, will override the default lexer
        LoadJSON(fnUserLexers);
    }

    // When the install lexers.json changed (a new install or a rebuild), add the lexers that the user's copy does not
    // have yet (a new language or a new theme). This way, new lexers are available without bumping LEXERS_VERSION.
    // The install file is only parsed when it changed
    const wxString installStamp = GetFileStamp(fnInstallLexers);
    if (!installStamp.empty() && clConfig::Get().Read(LEXERS_INSTALL_STAMP_STRING, wxString()) != installStamp) {
        if (!loadedInstallLexers) {
            size_t count = AddMissingLexers(fnInstallLexers);
            clINFO() << "Added" << count << "new lexers from:" << fnInstallLexers << endl;
            if (count > 0) {
                Save();
            }
        }
        clConfig::Get().Write(LEXERS_INSTALL_STAMP_STRING, installStamp);
    }

    clINFO() << "Success" << endl;
    // Update lexers versions
    clConfig::Get().Write(LEXERS_VERSION_STRING, LEXERS_VERSION);
}

void ColoursAndFontsManager::UpdateLexerColours(LexerConf::Ptr_t lexer, bool force)
{
    StyleProperty& defaultProp = lexer->GetProperty(0); // Default
    if (force || m_lexersVersion < 1) {
        // adjust line numbers
        if (lexer->IsDark()) {
            if (!defaultProp.IsNull()) {
                if (lexer->GetName() == "c++") {
                    defaultProp.SetFgColour(
                        wxColour(defaultProp.GetBgColour()).ChangeLightness(120).GetAsString(wxC2S_HTML_SYNTAX));
                }
            }

        } else {
            // don't adjust PHP and HTML default colours, since they also affects the various operators
            // foreground colours
            if (lexer->GetName() != "html" && lexer->GetName() != "text" && lexer->GetName() != "cmake" &&
                lexer->GetName() != "xml") {
                lexer->SetDefaultFgColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            }
        }
    }

    //=====================================================================
    // Second upgrade stage: adjust whitespace colour and fold margin
    //=====================================================================
    if (force || m_lexersVersion < 2) {
        // adjust line numbers
        StyleProperty& fold = lexer->GetProperty(FOLD_MARGIN_ATTR_ID);       // fold margin
        StyleProperty& whitespace = lexer->GetProperty(WHITE_SPACE_ATTR_ID); // whitespace
        if (lexer->IsDark()) {
            wxColour newCol = wxColour(defaultProp.GetBgColour()).ChangeLightness(110);

            fold.SetFgColour(newCol.GetAsString(wxC2S_HTML_SYNTAX));
            fold.SetBgColour(newCol.GetAsString(wxC2S_HTML_SYNTAX));
            whitespace.SetFgColour(newCol.GetAsString(wxC2S_HTML_SYNTAX));

        } else {
            wxColour newCol = wxColour(defaultProp.GetBgColour()).ChangeLightness(95);

            fold.SetFgColour(newCol.GetAsString(wxC2S_HTML_SYNTAX));
            fold.SetBgColour(newCol.GetAsString(wxC2S_HTML_SYNTAX));
            whitespace.SetFgColour(newCol.GetAsString(wxC2S_HTML_SYNTAX));
        }
    }

    //=====================================================================
    // Third upgrade stage: adjust whitespace colour and fold margin
    //=====================================================================
    if (force || m_lexersVersion < 3) {
        // remove the *.js;*.javascript from the C++ lexer
        if (lexer->GetName() == "c++") {
            lexer->SetFileSpec("*.cxx;*.hpp;*.cc;*.h;*.c;*.cpp;*.l;*.y;*.c++;*.hh;*.ipp;*.hxx;*.h++");
        }
    }

    if ((lexer->GetName() == "c++") && (lexer->GetFileSpec().IsEmpty() || !lexer->GetFileSpec().Contains("*.cpp"))) {
        lexer->SetFileSpec("*.cxx;*.hpp;*.cc;*.h;*.c;*.cpp;*.l;*.y;*.c++;*.hh;*.ipp;*.hxx;*.h++;*.ino");
    }

    // Add Arduino sketches files as C++ (*.ino)
    if (lexer->GetName() == "c++" && !lexer->GetFileSpec().Contains(".ino")) {
        lexer->SetFileSpec(lexer->GetFileSpec() + ";*.ino");
    }

    // Upgrade CSS colours
    if ((force || m_lexersVersion < 4) && lexer->GetName().Lower() == "css") {
        // adjust line numbers
        bool isDark = lexer->IsDark();
        StyleProperty& var = lexer->GetProperty(wxSTC_CSS_VARIABLE);
        StyleProperty& identifier = lexer->GetProperty(wxSTC_CSS_IDENTIFIER);
        StyleProperty& identifier2 = lexer->GetProperty(wxSTC_CSS_IDENTIFIER2);
        StyleProperty& identifier3 = lexer->GetProperty(wxSTC_CSS_IDENTIFIER3);
        StyleProperty& oper = lexer->GetProperty(wxSTC_CSS_OPERATOR);
        if (!var.IsNull()) {
            if (!identifier.IsNull()) {
                identifier.SetFgColour(var.GetFgColour());
            }
            if (!identifier2.IsNull()) {
                identifier2.SetFgColour(var.GetFgColour());
            }
            if (!identifier3.IsNull()) {
                identifier3.SetFgColour(var.GetFgColour());
            }
            if (!oper.IsNull()) {
                oper.SetFgColour(isDark ? "WHITE" : "BLACK");
            }
        }
    }

    if (force || m_lexersVersion < 5) {
        // Indentation guides (style #37)
        StyleProperty& indentGuides = lexer->GetProperty(37);
        indentGuides.SetFgColour(defaultProp.GetBgColour());
        indentGuides.SetBgColour(defaultProp.GetBgColour());
    }
}

void ColoursAndFontsManager::SetTheme(const wxString& themeName)
{
    LexerConf::Ptr_t lexer = GetLexer("c++", themeName);
    CHECK_PTR_RET(lexer);

    bool isDark = lexer->IsDark();
    wxString fallbackTheme;
    if (isDark) {
        fallbackTheme = "Atom One-Dark";
    } else {
        fallbackTheme = "Atom One Light";
    }

    const wxArrayString& lexers = GetAllLexersNames();
    for (size_t i = 0; i < lexers.size(); ++i) {
        wxArrayString themesForLexer = GetAvailableThemesForLexer(lexers.Item(i));
        if (themesForLexer.Index(themeName) == wxNOT_FOUND) {
            SetActiveTheme(lexers.Item(i), fallbackTheme);
        } else {
            SetActiveTheme(lexers.Item(i), themeName);
        }
    }
    SetGlobalTheme(themeName);
}

void ColoursAndFontsManager::LoadJSON(const wxFileName& path)
{
    if (!path.FileExists())
        return;

    clDEBUG() << "==> Loading lexer  <==" << endl;
    clDEBUG() << "Parsing file:" << path << endl;
    JSON root(path);
    JSONItem arr = root.toElement();

    clDEBUG() << "Building vector" << endl;
    auto vec = arr.GetAsVector();
    clDEBUG() << "Found" << vec.size() << "lexers" << endl;

    clDEBUG() << "Loading..." << endl;
    for (const auto& json : vec) {
        DoAddLexer(json);
    }
    clDEBUG() << "==> Success  <==" << endl;
}

size_t ColoursAndFontsManager::AddMissingLexers(const wxFileName& path)
{
    if (!path.FileExists()) {
        return 0;
    }

    // The lexers that are already loaded: "language\ntheme" (lower case)
    wxStringSet_t loaded;
    for (const auto& lexer : m_allLexers) {
        loaded.insert(lexer->GetName().Lower() + "\n" + lexer->GetThemeName().Lower());
    }

    JSON root(path);
    auto vec = root.toElement().GetAsVector();

    size_t count = 0;
    for (const auto& json : vec) {
        wxString key = json["Name"].toString().Lower() + "\n" + json["Theme"].toString().Lower();
        if (loaded.count(key)) {
            continue;
        }
        if (DoAddLexer(json)) {
            loaded.insert(key);
            ++count;
        }
    }
    return count;
}

LexerConf::Ptr_t ColoursAndFontsManager::DoAddLexer(JSONItem json)
{
    LexerConf::Ptr_t lexer(new LexerConf());
    lexer->FromJSON(json);

    wxString lexerName = lexer->GetName().Lower();
    if (lexerName.empty()) {
        return nullptr;
    }

    // ensure that the theme name is capitalized - this helps
    // when displaying the content in a wxListBox sorted
    wxString themeName = lexer->GetThemeName();
    themeName = themeName.Mid(0, 1).Capitalize() + themeName.Mid(1);
    lexer->SetThemeName(themeName);

    // Fix C++ lexer
    if (lexer->GetName() == "c++") {
        AddLexerKeywords(
            lexer, 0, {"override", "final", "constexpr", "co_return", "co_await", "co_yield", "requires", "concept"});
        wxString filespec = lexer->GetFileSpec();
        filespec.Replace("*.javascript", wxEmptyString);
        filespec.Replace("*.js", wxEmptyString);
        lexer->SetFileSpec(filespec);
    }

    if (lexer->GetName() == "diff") {
        if (lexer->IsDark()) {
            // Use more appropriate diff colours
            lexer->GetProperty(wxSTC_DIFF_DELETED)
                .SetFgColour(wxColour("RED").ChangeLightness(120).GetAsString(wxC2S_HTML_SYNTAX));
            lexer->GetProperty(wxSTC_DIFF_ADDED)
                .SetFgColour(wxColour("GREEN").ChangeLightness(120).GetAsString(wxC2S_HTML_SYNTAX));
        }
    }

    if (lexer->GetName() == "javascript") {
        AddLexerKeywords(lexer, 0, {"async", "await"});
    }

    // Hack: fix Java lexer which is using the same
    // file extensions as C++...
    if (lexer->GetName() == "java" && lexer->GetFileSpec().Contains(".cpp")) {
        lexer->SetFileSpec("*.java");
    }

    if (lexer->GetName() == "java") {
        AddLexerKeywords(lexer, 0, {"async", "await", "enum"});
    }

    // Append *.sqlite to the SQL lexer if missing
    if (lexer->GetName() == "sql" && !lexer->GetFileSpec().Contains(".sqlite")) {
        lexer->SetFileSpec(lexer->GetFileSpec() + ";*.sqlite");
    }

    // Hack2: since we now provide our own PHP and javaScript lexer, remove the PHP/JS extensions from
    // the HTML lexer
    if (lexer->GetName() == "html" &&
        (lexer->GetFileSpec().Contains(".php") || lexer->GetFileSpec().Contains("*.js"))) {
        lexer->SetFileSpec("*.htm;*.html;*.xhtml");
    }

    // Hack3: all the HTML support to PHP which have much more colour themes
    if (lexer->GetName() == "html" && lexer->GetFileSpec().Contains(".html")) {
        lexer->SetFileSpec("*.vbs;*.vbe;*.wsf;*.wsc;*.asp;*.aspx");
    }

    // Hack5: all the remove *.scss from the css lexer (it now has its own lexer)
    if (lexer->GetName() == "css" && lexer->GetFileSpec().Contains(".scss")) {
        lexer->SetFileSpec("*.css");
    }

    // Add *.less file extension to the css lexer
    if (lexer->GetName() == "css" && !lexer->GetFileSpec().Contains(".less")) {
        lexer->SetFileSpec(lexer->GetFileSpec() + ";*.less");
    }

    if (lexer->GetName() == "php" && !lexer->GetFileSpec().Contains(".ctp")) {
        lexer->SetFileSpec(lexer->GetFileSpec() + ";*.ctp");
    }

    if (lexer->GetName() == "innosetup" && !lexer->GetFileSpec().Contains(".iss.in")) {
        lexer->SetFileSpec(lexer->GetFileSpec() + ";*.iss.in");
    }

    // Add wxcp file extension to the JavaScript lexer
    if (lexer->GetName() == "javascript") {
        // remove the JSON file from the JavaScript
        if (lexer->GetFileSpec().Contains("*.json")) {
            auto specs = ::wxStringTokenize(lexer->GetFileSpec(), ";,", wxTOKEN_STRTOK);
            int where = specs.Index("*.json");
            if (where != wxNOT_FOUND) {
                specs.RemoveAt(where);
            }
            lexer->SetFileSpec(wxJoin(specs, ';'));
        }
        // wxCrafter files
        AddFileExtension(lexer, "*.wxcp");
        AddFileExtension(lexer, "*.qml");
        AddFileExtension(lexer, "*.ts");
        AddFileExtension(lexer, "*.tsx");

        const wxString ts_keywords = "break as any "
                                     "case implements boolean "
                                     "catch interface constructor "
                                     "class let declare "
                                     "const package get "
                                     "continue private module "
                                     "debugger protected require "
                                     "default public number "
                                     "delete static set "
                                     "do yield string "
                                     "else symbol "
                                     "enum type "
                                     "export from "
                                     "extends of "
                                     "false  "
                                     "finally  "
                                     "for  "
                                     "function  "
                                     "if  "
                                     "import  "
                                     "in  "
                                     "instanceof  "
                                     "new  "
                                     "null  "
                                     "readonly "
                                     "return  "
                                     "super  "
                                     "switch  "
                                     "this  "
                                     "throw  "
                                     "true  "
                                     "try  "
                                     "typeof  "
                                     "var  "
                                     "void  "
                                     "while  "
                                     "with ";
        wxArrayString arr_keywords = ::wxStringTokenize(ts_keywords, " \t\n", wxTOKEN_STRTOK);
        std::vector<wxString> vec_keywords;
        vec_keywords.reserve(arr_keywords.size());
        vec_keywords.insert(vec_keywords.end(), arr_keywords.begin(), arr_keywords.end());

        AddLexerKeywords(lexer, 0, vec_keywords);
    }

    // update script lexer with additional keywords
    if (lexer->GetName() == "script") {
        AddLexerKeywords(lexer,
                         0,
                         {"return",
                          "exit",
                          "local",
                          "function",
                          "export",
                          "case",
                          "esac",
                          "break",
                          "continue",
                          "mkdir",
                          "rm",
                          "ls",
                          "chmod",
                          "chown",
                          "pushd",
                          "popd"});
    }

    if (lexer->GetName() == "text") {
        lexer->SetFileSpec(wxEmptyString);
    }

    // Set the JavaScript keywords
    if (lexer->GetName() == "php" && !lexer->GetKeyWords(0).Contains("string")) {
        lexer->SetKeyWords("abstract and array as break case catch class clone const continue declare default "
                           "die do echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile "
                           "enum eval exit extends final finally fn for foreach function global goto if implements "
                           "include include_once instanceof insteadof interface isset list match namespace new or "
                           "print private protected public readonly require require_once return static switch throw "
                           "trait try unset use var while xor yield yield from true false null "
                           "__halt_compiler __class__ __dir__ __file__ __function__ __line__ __method__ "
                           "__namespace__ __trait__ parent self static mixed never iterable object resource "
                           "int float string bool callable void",
                           0);
    }

    if (lexer->GetName() == "python") {
        AddLexerKeywords(lexer, 0, {"await", "async", "True", "False", "None", "pass", "self"});
        lexer->SetKeyWords("", 1);
        lexer->SetKeyWords("", 2);
        lexer->SetKeyWords("", 3);
        lexer->SetKeyWords("", 4);
        auto& sp_word_0 = lexer->GetProperty(wxSTC_P_WORD);
        auto& sp_word_2 = lexer->GetProperty(wxSTC_P_WORD2);
        if (sp_word_2.GetFgColour() == sp_word_0.GetFgColour()) {
            // old configuration, don't set the variables fg colour to the same colour as the keywords
            sp_word_2.SetFgColour(lexer->GetProperty(wxSTC_P_DEFNAME).GetFgColour());
        }
    }

    // make sure we include Rakefile as a Ruby file
    if (lexer->GetName() == "ruby") {
        if (!lexer->GetFileSpec().Contains("Rakefile")) {
            lexer->SetFileSpec(lexer->GetFileSpec() + ";Rakefile");
        }
    }

    if (lexer->GetName() == "makefile" && !lexer->GetFileSpec().Contains("*akefile.am")) {
        lexer->SetFileSpec(lexer->GetFileSpec() + ";*akefile.in;*akefile.am");
    }

    if (lexer->GetName() == "properties") {
        AddFileExtension(lexer, "*.toml");
    }

    // .clangd is of type "yaml"
    if (lexer->GetName() == "yaml") {
        AddFileExtension(lexer, ".clangd");
    }

    if (lexer->GetName() == "fortran") {
        RemoveFileExtension(lexer, "*f");
        AddFileExtension(lexer, "*.f");
    }

    if (lexer->GetName() == "json") {
        AddFileExtension(lexer, "*.conf");
    }

    if (lexer->GetName() == "cmake") {
        AddLexerKeywords(lexer, 0, CMAKE_KEYWORDS);
    }

    // Upgrade the lexer colours
    UpdateLexerColours(lexer, false);

    if (m_lexersMap.count(lexerName) == 0) {
        m_lexersMap.insert({lexerName, ColoursAndFontsManager::Vec_t()});
    }

    ColoursAndFontsManager::Vec_t& vec = m_lexersMap.find(lexerName)->second;

    // Locate an instance with this name and theme in
    // both the m_alllexers and vector for this lexer
    // name
    ColoursAndFontsManager::Vec_t::iterator iter =
        std::find_if(vec.begin(), vec.end(), LexerConf::FindByNameAndTheme(lexer->GetName(), lexer->GetThemeName()));
    if (iter != vec.end()) {
        vec.erase(iter);
    }

    iter = std::find_if(
        m_allLexers.begin(), m_allLexers.end(), LexerConf::FindByNameAndTheme(lexer->GetName(), lexer->GetThemeName()));
    if (iter != m_allLexers.end()) {
        m_allLexers.erase(iter);
    }
    vec.push_back(lexer);
    m_allLexers.push_back(lexer);

    if (m_globalFont.IsOk()) {
        const wxString font_desc = m_globalFont.GetNativeFontInfoDesc();
        auto& props = lexer->GetLexerProperties();
        for (auto& prop : props) {
            prop.SetFontInfoDesc(font_desc);
        }
    }

    return lexer;
}

void ColoursAndFontsManager::AddLexer(LexerConf::Ptr_t lexer)
{
    CHECK_PTR_RET(lexer);
    DoAddLexer(lexer->ToJSON());
}

void ColoursAndFontsManager::SetGlobalFont(const wxFont& font)
{
    this->m_globalFont = font;

    // Loop for every lexer and update the font per style
    for (auto lexer : m_allLexers) {
        auto& props = lexer->GetLexerProperties();
        for (auto& sp : props) {
            sp.SetFontInfoDesc(FontUtils::GetFontInfo(font));
        }
    }
}

const wxFont& ColoursAndFontsManager::GetGlobalFont() const { return this->m_globalFont; }

bool ColoursAndFontsManager::ExportThemesToFile(const wxFileName& outputFile, const wxArrayString& names) const
{
    wxStringSet_t M;
    for (size_t i = 0; i < names.size(); ++i) {
        M.insert(names.Item(i).Lower());
    }

    JSON root(JsonType::Array);
    JSONItem arr = root.toElement();
    std::vector<LexerConf::Ptr_t> Lexers;
    for (const auto& lexer : m_allLexers) {
        if (M.empty() || M.count(lexer->GetThemeName().Lower())) {
            Lexers.push_back(lexer);
        }
    }
    for (const auto& lexer : Lexers) {
        arr.arrayAppend(lexer->ToJSON(true));
    }
    return FileUtils::WriteFileContent(outputFile, root.toElement().format());
}

bool ColoursAndFontsManager::ImportLexersFile(const wxFileName& inputFile, bool prompt)
{
    JSON root(inputFile);
    if (!root.isOk()) {
        clWARNING() << "Invalid lexers input file:" << inputFile << clEndl;
        return false;
    }

    if (prompt) {
        if (::wxMessageBox(_("Importing syntax highlight file will override any duplicate syntax highlight "
                             "settings.\nContinue?"),
                           "CodeLite",
                           wxICON_QUESTION | wxYES_NO | wxCANCEL | wxYES_DEFAULT,
                           nullptr) != wxYES) {
            return false;
        }
    }

    std::vector<LexerConf::Ptr_t> Lexers;
    JSONItem arr = root.toElement();
    int arrSize = arr.arraySize();
    for (int i = 0; i < arrSize; ++i) {
        JSONItem lexerObj = arr.arrayItem(i);
        LexerConf::Ptr_t lexer(new LexerConf());
        lexer->FromJSON(lexerObj);
        Lexers.push_back(lexer);
    }

    for (const auto& lexer : Lexers) {
        if (m_lexersMap.count(lexer->GetName()) == 0) {
            m_lexersMap[lexer->GetName()] = Vec_t();
        }
        Vec_t& v = m_lexersMap[lexer->GetName()];
        Vec_t::iterator iter = std::find_if(
            v.begin(), v.end(), [&](LexerConf::Ptr_t l) { return l->GetThemeName() == lexer->GetThemeName(); });
        if (prompt) {
            // Override this theme with the new one
            if (iter != v.end()) {
                // erase old lexer
                v.erase(iter);
            }
            v.push_back(lexer);
        } else {
            // We don't have this theme, add it
            if (iter == v.end()) {
                v.push_back(lexer);
            }
        }
    }

    // Rebuild "m_allLexers" after the merge
    m_allLexers.clear();
    for (const auto& p : m_lexersMap) {
        for (const auto& lexer : p.second) {
            m_allLexers.push_back(lexer);
        }
    }
    Save();
    Reload();
    return true;
}

wxArrayString ColoursAndFontsManager::GetAllThemes() const
{
    wxStringSet_t themes;
    for (const auto& lexer : m_allLexers) {
        themes.insert(lexer->GetThemeName());
    }
    wxArrayString arr;
    arr.reserve(themes.size());
    for (const wxString& name : themes) {
        arr.push_back(name);
    }
    return arr;
}

void ColoursAndFontsManager::OnAdjustTheme(clCommandEvent& event)
{
    event.Skip();
    if (event.GetInt() != XRCID("adjust-current-theme")) {
        return;
    }
    event.Skip(false);

    LexerConf::Ptr_t lexer = ColoursAndFontsManager::Get().GetLexer("text");
    if (!lexer) {
        return;
    }

    wxColour bgColour = GetBackgroundColourFromLexer(lexer);
    if (!bgColour.IsOk()) {
        return;
    }

    // Notify this change
    clCommandEvent evt(wxEVT_CMD_COLOURS_FONTS_UPDATED);
    EventNotifier::Get()->AddPendingEvent(evt);
}

wxColour ColoursAndFontsManager::GetBackgroundColourFromLexer(LexerConf::Ptr_t lexer) const
{
    if (!lexer) {
        return wxNullColour;
    }
    wxColour bgColour;
    if (lexer->IsDark()) {
        bgColour = lexer->GetProperty(0).GetBgColour();
        bgColour = bgColour.ChangeLightness(110);
    } else {
        bgColour = lexer->GetProperty(0).GetBgColour();
        bgColour = bgColour.ChangeLightness(95);
    }
    return bgColour;
}

bool ColoursAndFontsManager::IsDarkTheme() const
{
    LexerConf::Ptr_t lexer = GetLexer("text");
    if (!lexer) {
        return false;
    }
    return lexer->IsDark();
}

void ColoursAndFontsManager::SetThemeTextSelectionColours(const wxString& theme_name,
                                                          const wxColour& bg,
                                                          const wxColour& fg,
                                                          bool useCustomerFgColour)
{
    wxString theme_name_lc = theme_name.Lower();
    for (auto& lexer : m_allLexers) {
        if (lexer->GetThemeName().CmpNoCase(theme_name) == 0) {
            auto& sp = lexer->GetProperty(SEL_TEXT_ATTR_ID);
            sp.SetBgColour(bg.GetAsString(wxC2S_HTML_SYNTAX));
            sp.SetFgColour(fg.GetAsString(wxC2S_HTML_SYNTAX));
            lexer->SetUseCustomTextSelectionFgColour(useCustomerFgColour);
        }
    }
}

wxFont ColoursAndFontsManager::GetFixedFont(bool smaller) const
{
    auto lexer = GetLexer("text");
    auto font = lexer->GetFontForStyle(0, EventNotifier::Get()->TopFrame());
#ifndef __WXMAC__
    if (smaller) {
        font.SetFractionalPointSize(font.GetPointSize() * 0.9);
    }
#else
    wxUnusedVar(smaller);
#endif
    return font;
}

void ColoursAndFontsManager::LoadDb(const wxFileName& path)
{
    // loading themes from sqlite db
    wxUnusedVar(path);
}

void ColoursAndFontsManager::LoadLexersFromJSON()
{
    // load the lexers from the file
    LoadLexersFromFile();
}

void ColoursAndFontsManager::SetGlobalLineNumbersColour(const wxColour& col, bool dark_theme)
{
    // Loop for every lexer and update the font per style
    for (auto lexer : m_allLexers) {
        if ((lexer->IsDark() && dark_theme) || (!lexer->IsDark() && !dark_theme)) {
            auto& prop = lexer->GetProperty(LINE_NUMBERS_ATTR_ID);
            prop.SetFgColour(col.GetAsString(wxC2S_HTML_SYNTAX));
        }
    }
}
