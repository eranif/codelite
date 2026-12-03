////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////
//
// copyright            : (C) 2008 by Eran Ifrah
// file name            : app.cpp
//
// -------------------------------------------------------------------------
// A
//              _____           _      _     _ _
//             /  __ \         | |    | |   (_) |
//             | /  \/ ___   __| | ___| |    _| |_ ___
//             | |    / _ \ / _  |/ _ \ |   | | __/ _ )
//             | \__/\ (_) | (_| |  __/ |___| | ||  __/
//              \____/\___/ \__,_|\___\_____/_|\__\___|
//
//                                                  F i l e
//
//    This program is free software; you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation; either version 2 of the License, or
//    (at your option) any later version.
//
//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////

#include "app.h"

#include "StackWalker/StackWalker.hpp"

#include <algorithm>
#include <filesystem>
#include <thread>
#include <vector>

#ifdef __WXGTK__
#include "exelocator.h"
#endif

#ifdef __WXMSW__
#include "CompilerLocator/CompilerLocatorCygwin.h"
#include "cl_registry.h"
#include "procutils.h"
#endif

#include "BlockTimer.hpp"
#include "ColoursAndFontsManager.h"
#include "FontUtils.hpp"
#include "Keyboard/clKeyboardManager.h"
#include "SideBar.hpp"
#include "SocketAPI/clSocketClient.h"
#include "autoversion.h"
#include "clSystemSettings.h"
#include "cl_config.h"
#include "conffilelocator.h"
#include "editor_config.h"
#include "environmentconfig.h"
#include "envvarlist.h"
#include "file_logger.h"
#include "fileexplorer.h"
#include "fileextmanager.h"
#include "fileutils.h"
#include "frame.h"
#include "globals.h"
#include "manager.h"
#include "pluginmanager.h"
#include "resources/clXmlResource.hpp"
#include "singleinstancethreadjob.h"

#include <wx/dir.h>
#include <wx/fontenum.h>
#include <wx/msgdlg.h>
#include <wx/persist.h>
#include <wx/regex.h>
#include <wx/socket.h>
#include <wx/sysopt.h>
#include <wx/tooltip.h>
#include <wx/txtstrm.h>
#include <wx/utils.h>
#include <wx/wfstream.h>

// #define __PERFORMANCE
#include "performance.h"

//////////////////////////////////////////////
// Define the version string for this CodeLite
//////////////////////////////////////////////

#if defined(__WXMAC__) || defined(__WXGTK__)
#include <signal.h> // sigprocmask
#include <sys/wait.h>
#endif

#ifdef __WXMSW__
#include <DbgHelp.h>
#include <io.h>
#include <time.h>
#include <wx/msw/registry.h> //registry keys

// Windows Unhandled Exception Filter (Last Exception Block)
static const char* GetExceptionCodeString(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
        return "Access Violation";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        return "Array Bounds Exceeded";
    case EXCEPTION_BREAKPOINT:
        return "Breakpoint";
    case EXCEPTION_DATATYPE_MISALIGNMENT:
        return "Datatype Misalignment";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        return "Float Divide by Zero";
    case EXCEPTION_FLT_INVALID_OPERATION:
        return "Float Invalid Operation";
    case EXCEPTION_FLT_OVERFLOW:
        return "Float Overflow";
    case EXCEPTION_FLT_STACK_CHECK:
        return "Float Stack Check";
    case EXCEPTION_FLT_UNDERFLOW:
        return "Float Underflow";
    case EXCEPTION_ILLEGAL_INSTRUCTION:
        return "Illegal Instruction";
    case EXCEPTION_IN_PAGE_ERROR:
        return "In Page Error";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return "Integer Divide by Zero";
    case EXCEPTION_INT_OVERFLOW:
        return "Integer Overflow";
    case EXCEPTION_INVALID_DISPOSITION:
        return "Invalid Disposition";
    case EXCEPTION_NONCONTINUABLE_EXCEPTION:
        return "Noncontinuable Exception";
    case EXCEPTION_PRIV_INSTRUCTION:
        return "Privileged Instruction";
    case EXCEPTION_SINGLE_STEP:
        return "Single Step";
    case EXCEPTION_STACK_OVERFLOW:
        return "Stack Overflow";
    default:
        return "Unknown Exception";
    }
}

LONG WINAPI CodeLiteUnhandledExceptionFilter(EXCEPTION_POINTERS* exceptionInfo)
{
    // Generate crash dump file with timestamp
    SYSTEMTIME st;
    GetLocalTime(&st);

    wxString crashDumpPath = wxStandardPaths::Get().GetUserDataDir();
    if (!wxDirExists(crashDumpPath)) {
        wxFileName::Mkdir(crashDumpPath, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    }

    wxString dumpFileName = wxString::Format(wxT("%s\\codelite_crash_%04d%02d%02d_%02d%02d%02d.dmp"),
                                             crashDumpPath,
                                             st.wYear,
                                             st.wMonth,
                                             st.wDay,
                                             st.wHour,
                                             st.wMinute,
                                             st.wSecond);

    // Get the executable path for the debug command
    wxString exePath;
    wxChar buf[MAX_PATH];
    if (GetModuleFileNameW(nullptr, buf, MAX_PATH) > 0) {
        exePath = buf;
    } else {
        exePath = wxT("codelite.exe");
    }

    // Create the dump file
    HANDLE hFile =
        CreateFileW(dumpFileName.wc_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (hFile != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mdei;
        mdei.ThreadId = GetCurrentThreadId();
        mdei.ExceptionPointers = exceptionInfo;
        mdei.ClientPointers = FALSE;

        // Write the minidump with full memory
        MINIDUMP_TYPE dumpType = (MINIDUMP_TYPE)(MiniDumpWithFullMemory | MiniDumpWithHandleData |
                                                 MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);

        BOOL success =
            MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, dumpType, &mdei, nullptr, nullptr);

        CloseHandle(hFile);

        if (success) {
            // Build ready-to-use debug commands
            wxString lldbCommand = wxString::Format(wxT("lldb \"%s\" -c \"%s\""), exePath, dumpFileName);
            wxString gdbCommand = wxString::Format(wxT("gdb \"%s\" -c \"%s\""), exePath, dumpFileName);

            gdbCommand.Replace("\\", "/");
            lldbCommand.Replace("\\", "/");

            // Log to SYSTEM log with copy-paste ready commands
            clSYSTEM() << "======================================";
            clSYSTEM() << "CODELITE CRASHED";
            clSYSTEM() << "======================================";
            clSYSTEM() << "Exception: 0x"
                       << wxString::Format(wxT("%08X"), exceptionInfo->ExceptionRecord->ExceptionCode) << " ("
                       << GetExceptionCodeString(exceptionInfo->ExceptionRecord->ExceptionCode) << ")";
            clSYSTEM() << "Address: "
                       << wxString::Format(wxT("0x%p"), exceptionInfo->ExceptionRecord->ExceptionAddress);
            clSYSTEM() << "Minidump: " << dumpFileName;
            clSYSTEM() << "";
            clSYSTEM() << "To debug with LLDB (copy & paste):";
            clSYSTEM() << "  " << lldbCommand;
            clSYSTEM() << "To debug with GDB (copy & paste):";
            clSYSTEM() << "  " << gdbCommand;
            clSYSTEM() << "======================================";
        }
    }

    // Return to let the default handler terminate the application
    // or return EXCEPTION_CONTINUE_SEARCH to pass to the next handler
    return EXCEPTION_EXECUTE_HANDLER;
}

// Enable debug privileges for better crash dumps
void EnableDebugPriv()
{
    HANDLE hToken;
    LUID luid;
    TOKEN_PRIVILEGES tkp;

    OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken);

    LookupPrivilegeValue(nullptr, SE_DEBUG_NAME, &luid);

    tkp.PrivilegeCount = 1;
    tkp.Privileges[0].Luid = luid;
    tkp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    AdjustTokenPrivileges(hToken, false, &tkp, sizeof(tkp), nullptr, nullptr);

    CloseHandle(hToken);
}
#endif

#ifdef __WXMAC__
#include <mach-o/dyld.h>

// On Mac we determine the base path using system call
// _NSGetExecutablePath(path, &path_len);
wxString MacGetBasePath()
{
    char path[257];
    uint32_t path_len = 256;
    _NSGetExecutablePath(path, &path_len);

    // path now contains
    // CodeLite.app/Contents/MacOS/
    wxFileName fname(wxString(path, wxConvUTF8));

    // remove he MacOS part of the exe path
    wxString file_name = fname.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR);
    wxString rest;
    file_name.EndsWith(wxT("MacOS/"), &rest);
    rest.Append(wxT("SharedSupport/"));

    return rest;
}
#endif

#ifdef __WXMSW__
/// CodeLite is a GUI application: when it starts from cmd.exe or PowerShell, it has no stdout. In this case, write to
/// the console of the parent process. A terminal that gives CodeLite a pipe (for example, MSYS2) needs nothing.
static void AttachToParentConsole()
{
    HANDLE handle = ::GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle != nullptr && handle != INVALID_HANDLE_VALUE) {
        return;
    }

    if (::AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* fp = ::freopen("CONOUT$", "w", stdout);
        wxUnusedVar(fp);
        std::cout.clear();
    }
}

/// Return true if stdout writes to a console, and not to a pipe or a file
static bool IsStdoutConsole()
{
    // A GUI application without stdout has a negative file descriptor: _get_osfhandle() must not see it, because it
    // calls the invalid parameter handler
    int fd = ::_fileno(stdout);
    if (fd < 0) {
        return false;
    }
    HANDLE handle = reinterpret_cast<HANDLE>(::_get_osfhandle(fd));
    return handle != INVALID_HANDLE_VALUE && ::GetFileType(handle) == FILE_TYPE_CHAR;
}
#endif

///////////////////////////////////////////////////////////////////

static const wxCmdLineEntryDesc cmdLineDesc[] = {
    {wxCMD_LINE_SWITCH, "v", "version", "Print current version", wxCMD_LINE_VAL_STRING, wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_SWITCH, "h", "help", "Print usage", wxCMD_LINE_VAL_STRING, wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_SWITCH,
     "n",
     "no-plugins",
     "Start CodeLite without any plugins",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_SWITCH,
     "r",
     "perf",
     "Enable performance measurments",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "g",
     "dbg",
     "Start CodeLite's GDB debugger to debug an executable",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "l",
     "line",
     "Open the file at a given line number",
     wxCMD_LINE_VAL_NUMBER,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "b",
     "basedir",
     "Use this path as the CodeLite installation path (Windows only)",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "d",
     "datadir",
     "Use this path as the CodeLite data path",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "w",
     "dbg-dir",
     "When started with --dbg, set the working directory for the debugger",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "p",
     "with-plugins",
     "Comma separated list of plugins to load",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_OPTION,
     "L",
     "log-level",
     "Set the log level (error, warning, info, debug, trace). Overrides the configured level",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_SWITCH,
     nullptr,
     "stdout",
     "Print the log to stdout and not to the log file",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_PARAM,
     nullptr,
     nullptr,
     "Input file",
     wxCMD_LINE_VAL_STRING,
     wxCMD_LINE_PARAM_MULTIPLE | wxCMD_LINE_PARAM_OPTIONAL},
    {wxCMD_LINE_NONE},
};

static void massCopy(const wxString& sourceDir, const wxString& spec, const wxString& destDir)
{
    wxArrayString files;
    wxDir::GetAllFiles(sourceDir, &files, spec, wxDIR_FILES);
    for (size_t i = 0; i < files.GetCount(); i++) {
        wxFileName fn(files.Item(i));
        wxCopyFile(files.Item(i), destDir + wxT("/") + fn.GetFullName());
    }
}
#ifndef __WXMSW__
namespace
{
void ChildTerminatedSignalHandler(int signo)
{
    int status;
    while (true) {
        pid_t pid = ::waitpid(-1, &status, WNOHANG);
        if (pid > 0) {
            // waitpid succeeded
            IProcess::SetProcessExitCode(pid, WEXITSTATUS(status));
        } else {
            break;
        }
    }
}

// Block/Restore sigchild
struct sigaction old_behavior;
struct sigaction new_behavior;
void CodeLiteBlockSigChild()
{
    sigfillset(&new_behavior.sa_mask);
    new_behavior.sa_handler = ChildTerminatedSignalHandler;
    new_behavior.sa_flags = 0;
    sigaction(SIGCHLD, &new_behavior, &old_behavior);
}

void on_sigpipe(int sig)
{
    clERROR() << "Received SIGPIPE!" << endl;
    signal(SIGPIPE, on_sigpipe);
}

void on_sigabrt(int sig)
{
    // wxHandleFatalExceptions() only installs handlers for SIGFPE/SIGILL/SIGBUS/SIGSEGV, not
    // SIGABRT (raised e.g. by an uncaught C++ exception, a failed libc assertion, or heap
    // corruption detected by glibc). Dump a stack trace here too, then restore the default
    // handler and re-raise so the process still terminates (and still core dumps) as expected.
    StackWalker::Dump({"CODELITE CRASHED (SIGABRT)"}, true);
    signal(sig, SIG_DFL);
    raise(sig);
}
} // namespace
#endif

IMPLEMENT_APP(CodeLiteApp)

#ifdef __WXMAC__
#define MENU_XRC "menu.macos.xrc"
#else
#define MENU_XRC "menu.xrc"
#endif

extern void InitXmlResource();
CodeLiteApp::CodeLiteApp()
    : m_pMainFrame(nullptr)
    , m_singleInstance(nullptr)
    , m_pluginLoadPolicy(PP_All)
    , m_startedInDebuggerMode(false)
{
}

CodeLiteApp::~CodeLiteApp()
{
    wxImage::CleanUpHandlers();
    delete m_singleInstance;
}

static wxLogNull NO_LOG;

namespace
{
// The bundled font that is used as the default monospaced font (file name and the font family name)
#ifdef __WXGTK__
// "Iosevka Term" is not known to Pango after wxFont::AddPrivateFont() on Linux, use the regular Iosevka
const wxString kDefaultFontFile = "Iosevka-Regular.ttf";
const wxString kDefaultFontFace = "Iosevka";
#else
const wxString kDefaultFontFile = "IosevkaTerm-Regular.ttf";
const wxString kDefaultFontFace = "Iosevka Term";
#endif

/// Make the fonts shipped with CodeLite available to this process. Must run before any window is created.
void LoadBundledFonts()
{
#if wxUSE_PRIVATE_FONTS
#ifdef __WXOSX__
    // on macOS the fonts must be under Contents/Resources/Fonts (see ATSApplicationFontsPath in Info.plist)
    wxFileName fonts_dir{wxStandardPaths::Get().GetResourcesDir(), wxEmptyString};
    fonts_dir.AppendDir("Fonts");
#else
    wxFileName fonts_dir{clStandardPaths::Get().GetDataDir(), wxEmptyString};
    fonts_dir.AppendDir("fonts");
#endif
    if (!fonts_dir.DirExists()) {
        return;
    }

    wxArrayString font_files;
    wxDir::GetAllFiles(fonts_dir.GetPath(), &font_files, "*.?tf", wxDIR_FILES);
    for (const wxString& font_file : font_files) {
        if (wxFont::AddPrivateFont(font_file)) {
            clINFO() << "Loaded bundled font:" << font_file << endl;
            if (wxFileName{font_file}.GetFullName() == kDefaultFontFile) {
                // our default font, use it
                FontUtils::SetBundledMonospacedFace(kDefaultFontFace);
#if wxUSE_FONTENUM
                if (!wxFontEnumerator::IsValidFacename(kDefaultFontFace)) {
                    clWARNING() << "The font face" << kDefaultFontFace
                                << "is not known to the system after loading:" << font_file << endl;
                }
#endif
            }
        } else {
            clWARNING() << "Failed to load bundled font:" << font_file << endl;
        }
    }

    const wxFont default_font = FontUtils::GetDefaultMonospacedFont();
    clINFO() << "Default monospaced font: ok=" << default_font.IsOk() << ", face=" << default_font.GetFaceName()
             << ", desc=" << default_font.GetNativeFontInfoDesc() << endl;
#endif // wxUSE_PRIVATE_FONTS
}
} // namespace

#if defined(__WXGTK__)
#if defined(USE_OPENGL) && USE_OPENGL
// From <gdk/gdk.h>. The GTK headers are not on our include path, and this function is in libgdk, which we link anyway.
extern "C" void gdk_set_allowed_backends(const char* backends);
#endif

bool CodeLiteApp::Initialize(int& argc, wxChar** argv)
{
#if defined(USE_OPENGL) && USE_OPENGL
    // With the OpenGL terminal, use X11 (XWayland on a Wayland desktop) and not Wayland. On Wayland, wxWidgets draws a
    // wxGLCanvas in its own subsurface: it is destroyed and made again each time the canvas is hidden and shown, which
    // flickers when the user switches the tab, and the subsurface follows a resize of the window late. X11 has neither
    // problem. Wayland is still the fallback when there is no X server. GDK_BACKEND wins when it is set.
    // This must run before GTK starts, which is in wxApp::Initialize().
    if (!wxGetEnv("GDK_BACKEND", nullptr)) {
        gdk_set_allowed_backends("x11,wayland");
        // On X11 the window manager draws the title bar, and mutter makes it light or dark from the system setting, not
        // from the application. Let GTK draw the title bar (client side decorations, as on Wayland), so it follows the
        // GTK theme and the appearance of the application.
        if (!wxGetEnv("GTK_CSD", nullptr)) {
            wxSetEnv("GTK_CSD", "1");
        }
    }
#endif
    return wxApp::Initialize(argc, argv);
}
#endif // __WXGTK__

#ifdef __WXMSW__
namespace
{
// The number of crash dumps (codelite_crash_*.dmp) that are kept in the user data folder
// crash dumps on Windows are large (600MB-1GB)
constexpr size_t kMaxCrashDumps = 2;

// Keep only the newest crash dumps in `dir`. The file names contain the date and time
// (codelite_crash_YYYYMMDD_HHMMSS.dmp), so sorting the names sorts them by age.
// It runs in a background thread: it uses no logger and no wx object, and it ignores the errors.
void DeleteOldCrashDumps(const std::filesystem::path& dir, size_t keep)
{
    LOG_IF_DEBUG { clDEBUG() << "Cleaning up old creash files" << endl; }
    std::vector<std::filesystem::path> dumps;
    std::error_code ec;
    for (std::filesystem::directory_iterator it{dir, ec}, end; !ec && it != end; it.increment(ec)) {
        std::error_code fileEc;
        // Compare the wide name: converting it to the narrow code page can throw
        const std::wstring name = it->path().filename().wstring();
        if (name.starts_with(L"codelite_crash_") && name.ends_with(L".dmp") && it->is_regular_file(fileEc)) {
            dumps.push_back(it->path());
        }
    }
    if (dumps.size() <= keep) {
        return;
    }

    size_t count{0};
    std::sort(dumps.begin(), dumps.end(), [](const auto& a, const auto& b) { return a.filename() < b.filename(); });
    for (size_t i = 0; i < dumps.size() - keep; ++i) {
        LOG_IF_DEBUG
        {
            clDEBUG() << "Deleting crash file:" << wxString::FromUTF8(dumps[i].filename().string()) << endl;
        }
        std::filesystem::remove(dumps[i], ec);
        ++count;
    }
    clSYSTEM() << "Successfully deleted" << count << "old crash files" << endl;
}
} // namespace
#endif

bool CodeLiteApp::OnInit()
{
#if defined(__WXOSX__)
    SetAppName(wxT("CodeLite"));
#else
    SetAppName(wxT("codelite"));
#endif

#ifdef __WXGTK__
    // We need to set the installation prefix on GTK for some reason (mainly debug builds)
    wxString installationDir(INSTALL_DIR);
    installationDir.RemoveLast(sizeof("/share/codelite") - 1);
    wxStandardPaths::Get().SetInstallPrefix(installationDir);
#endif

#if defined(__WXGTK__) || defined(__WXMAC__)
    // block signal pipe
    sigset_t mask_set;
    sigemptyset(&mask_set);
    sigaddset(&mask_set, SIGPIPE);
    sigaddset(&mask_set, SIGTTIN);
    sigprocmask(SIG_SETMASK, &mask_set, nullptr);

    // CodeLite is a MT app, use pthread_sigmask()
    sigset_t thr_mask_set;
    sigemptyset(&thr_mask_set);
    sigaddset(&thr_mask_set, SIGPIPE);
    sigaddset(&thr_mask_set, SIGTTIN);
    pthread_sigmask(SIG_SETMASK, &thr_mask_set, nullptr);

    // Handle sigchld
    CodeLiteBlockSigChild();
    signal(SIGPIPE, on_sigpipe);

    // wxHandleFatalExceptions() (below) does not cover SIGABRT; dump a stack trace for it too,
    // then let CodeLite crash normally.
    signal(SIGABRT, on_sigabrt);
#endif
    wxSocketBase::Initialize();

#ifdef __WXMAC__
    wxSystemOptions::SetOption("mac.window-plain-transition", "0");
#endif

    // Redirect all error messages to stderr
    wxLog::SetActiveTarget(new wxLogStderr());

#if wxUSE_ON_FATAL_EXCEPTION
    // turn on fatal exceptions handler
    wxHandleFatalExceptions(true);
#endif

#ifdef __WXMSW__
    // HiDPI support
    using SetProcessDPIAwareFunc = BOOL(WINAPI*)();
    HINSTANCE user32Dll = LoadLibrary(L"User32.dll");
    if (user32Dll) {
        SetProcessDPIAwareFunc pFunc = (SetProcessDPIAwareFunc)GetProcAddress(user32Dll, "SetProcessDPIAware");
        if (pFunc) {
            pFunc();
        }
        FreeLibrary(user32Dll);
    }

    // Install Windows crash handler (Last Exception Block)
    SetUnhandledExceptionFilter(CodeLiteUnhandledExceptionFilter);
    EnableDebugPriv();
#endif

    wxLog::EnableLogging(false);
    wxString homeDir(wxEmptyString);

    // parse command line
    m_parser.SetDesc(cmdLineDesc);
    m_parser.SetCmdLine(wxAppBase::argc, wxAppBase::argv);
    if (m_parser.Parse(false) != 0) {
        PrintUsage(m_parser);
        return false;
    }

    wxString newDataDir(wxEmptyString);
    if (m_parser.Found(wxT("d"), &newDataDir)) {
        // ensure that the data dir exists
        wxFileName dd(newDataDir, wxEmptyString);
        if (dd.IsRelative()) {
            dd.MakeAbsolute();
        }
        if (!dd.DirExists()) {
            dd.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        }
        clStandardPaths::Get().SetUserDataDir(dd.GetFullPath());
    }

    if (m_parser.Found(wxT("r"))) {
        // Performance mode enabled.
        BlockTimer::Enable();
    }

    // Init resources and add the PNG handler
    wxSystemOptions::SetOption(_T("msw.remap"), 0);
    wxSystemOptions::SetOption("msw.notebook.themed-background", 1);
    clXmlResource::Init();

    ::wxInitAllImageHandlers();
#if wxCHECK_VERSION(3, 3, 0)
    int appearance = clConfig::Get().Read("CodeLiteAppearance", 0);
    switch (appearance) {
    case 1:
        // force dark
        SetAppearance(Appearance::Dark);
        break;
    case 2:
        SetAppearance(Appearance::Light);
        break;
    default:
        // use system default
        SetAppearance(Appearance::System);
        break;
    }
#endif

#ifndef CL_DEBUG_BUILD
    // don't show the splash in debug builds
    bool show_splash = clConfig::Get().Read("ShowSplashScreen", true);
    if (show_splash) {
        wxBitmap bitmap;
        wxFileName splashscreen_png(clStandardPaths::Get().GetDataDir(), "splashscreen.png");
        splashscreen_png.AppendDir("images");

        if (splashscreen_png.FileExists() && bitmap.LoadFile(splashscreen_png.GetFullPath(), wxBITMAP_TYPE_PNG)) {
            wxSplashScreen* splash = new wxSplashScreen(bitmap,
                                                        wxSPLASH_CENTRE_ON_SCREEN | wxSPLASH_TIMEOUT,
                                                        2000,
                                                        nullptr,
                                                        -1,
                                                        wxDefaultPosition,
                                                        wxDefaultSize,
                                                        wxBORDER_SIMPLE | wxSTAY_ON_TOP);
            wxUnusedVar(splash);
        }
        wxYield();
    }
#endif

    InitXmlResource();

    if (m_parser.Found("g", &m_exeToDebug)) {
        SetStartedInDebuggerMode(true);
        // Check to see if the user also passed "--working-directory" switch
        m_parser.Found("w", &m_debuggerWorkingDirectory);
        for (size_t i = 0; i < m_parser.GetParamCount(); ++i) {
            m_debuggerArgs << m_parser.GetParam(i) << " ";
        }
    }

    // check for single instance
    if (!IsSingleInstance(m_parser)) {
        return false;
    }

    if (m_parser.Found(wxT("h"))) {
        // print usage
        PrintUsage(m_parser);
        return false;
    }

    if (m_parser.Found(wxT("v"))) {
// print version
#ifdef __WXMSW__
        ::wxMessageBox(wxString() << "CodeLite IDE v" << CODELITE_VERSION_STRING, "CodeLite");
#else
        wxPrintf("CodeLite IDE v%s\n", CODELITE_VERSION_STRING);
#endif
        return false;
    }

    // When launching CodeLite as a debugger interface, disable the plugins
    if (m_parser.Found(wxT("n")) || IsStartedInDebuggerMode()) {
        // Load CodeLite without plugins
        SetPluginLoadPolicy(PP_None);
    }

    wxString plugins;
    if (m_parser.Found(wxT("p"), &plugins)) {
        wxArrayString pluginsArr = ::wxStringTokenize(plugins, wxT(","));
        // Trim and make lower case
        for (size_t i = 0; i < pluginsArr.GetCount(); i++) {
            pluginsArr.Item(i).Trim().Trim(false).MakeLower();
        }

        // Load CodeLite without plugins
        SetAllowedPlugins(pluginsArr);
        SetPluginLoadPolicy(PP_FromList);
    }

#if defined(__WXMSW__)
    wxString newBaseDir;
    if (m_parser.Found(wxT("b"), &newBaseDir)) {
        wxFileName bd(newBaseDir, wxEmptyString);
        if (bd.IsRelative()) {
            bd.MakeAbsolute();
        }
        homeDir = bd.GetPath();
    } else {
        wxFileName execfpath(clStandardPaths::Get().GetExecutablePath());
        if (execfpath.GetDirs().Last().IsSameAs("bin")) {
            execfpath.RemoveLastDir();
        }
        homeDir = execfpath.GetPath() + wxT("/share/codelite");
    }
    clStandardPaths::Get().SetDataDir(homeDir);
#endif

    // Set the global log file verbosity. NB Doing this earlier seems to break wxGTK debug output when debugging
    // CodeLite itself :/
    int log_level = clConfig::Get().Read(kConfigLogVerbosity, FileLogger::Error);
    wxString log_level_str;
    if (m_parser.Found(wxT("L"), &log_level_str)) {
        // the command line takes precedence over the configured level
        log_level = FileLogger::GetVerbosityAsNumber(log_level_str);
    }
    if (m_parser.Found("stdout")) {
#ifdef __WXMSW__
        AttachToParentConsole();
#endif
        FileLogger::SetLogToStdout(true);
    }
    FileLogger::OpenLog("codelite.log", log_level);
    clDEBUG() << "Starting codelite..." << endl;

#ifdef __WXMSW__
    // Remove the old crash dumps left by earlier runs. Do it in the background, so the startup is not blocked.
    // The thread is detached: it uses only its own copy of the path, so it is safe if it runs while CodeLite exits.
    std::thread([dumpDir = std::filesystem::path{wxStandardPaths::Get().GetUserDataDir().ToStdWstring()}]() {
        // An exception that leaves a detached thread ends the process: catch everything
        try {
            DeleteOldCrashDumps(dumpDir, kMaxCrashDumps);
        } catch (...) {
            // Intentional: nothing can be reported from this thread at startup
        }
    }).detach();
#endif

    // The log is ready: load the bundled fonts (must be done before the main frame is created)
    LoadBundledFonts();

#ifdef __WXMSW__
    if (FileLogger::IsLogToStdout() && IsStdoutConsole()) {
        // The log is written to the console: FreeConsole() would stop it
        clSYSTEM() << "--stdout: CodeLite stays attached to the console" << endl;
    } else if (FreeConsole()) {
        clDEBUG() << "Successfully detached from console" << endl;
    }
#endif

    // Copy gdb pretty printers from the installation folder to a writeable location
    // this is  needed because python complies the files and in most cases the user
    // running CodeLite has no write permissions to /usr/share/codelite/...
    DoCopyGdbPrinters();

    // Since GCC 4.8.2 gcc has a default colored output
    // which breaks CodeLite output parsing
    // to disable this, we need to set GCC_COLORS to an empty
    // string.
    // https://sourceforge.net/p/codelite/bugs/946/
    // http://gcc.gnu.org/onlinedocs/gcc/Language-Independent-Options.html
    ::wxSetEnv("GCC_COLORS", "");

#if defined(__WXGTK__)
    if (homeDir.IsEmpty()) {
        homeDir = clStandardPaths::Get()
                      .GetUserDataDir(); // By default, ~/Library/Application Support/codelite or ~/.codelite
        if (!wxFileName::Exists(homeDir)) {
            wxLogNull noLog;
            wxFileName::Mkdir(homeDir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
            wxCHECK_MSG(wxFileName::DirExists(homeDir), false, "Failed to create the requested data dir");
        }

        // Create the directory structure
        wxLogNull noLog;
        wxMkdir(homeDir);
        wxMkdir(homeDir + wxT("/lexers/"));
        wxMkdir(homeDir + wxT("/rc/"));
        wxMkdir(homeDir + wxT("/images/"));
        wxMkdir(homeDir + wxT("/templates/"));
        wxMkdir(homeDir + wxT("/config/"));

        // copy the settings from the global location if needed
        wxString installPath(INSTALL_DIR, wxConvUTF8);
        if (!CopySettings(homeDir, installPath))
            return false;
        ManagerST::Get()->SetInstallDir(installPath);

    } else {
        wxFileName fn(homeDir);
        fn.MakeAbsolute();
        ManagerST::Get()->SetInstallDir(fn.GetFullPath());
    }

#elif defined(__WXMAC__)
    homeDir = clStandardPaths::Get().GetUserDataDir();
    if (!wxFileName::Exists(homeDir)) {
        wxLogNull noLog;
        wxFileName::Mkdir(homeDir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        wxCHECK_MSG(wxFileName::DirExists(homeDir), false, "Failed to create the requested data dir");
    }

    {
        wxLogNull noLog;

        // Create the directory structure
        wxMkdir(homeDir);
        wxMkdir(homeDir + wxT("/lexers/"));
        wxMkdir(homeDir + wxT("/rc/"));
        wxMkdir(homeDir + wxT("/images/"));
        wxMkdir(homeDir + wxT("/templates/"));
        wxMkdir(homeDir + wxT("/config/"));
    }

    wxString installPath(MacGetBasePath());
    ManagerST::Get()->SetInstallDir(installPath);
    // copy the settings from the global location if needed
    CopySettings(homeDir, installPath);

#else //__WXMSW__
    if (homeDir.IsEmpty()) { // did we got a basedir from user?
        homeDir = clStandardPaths::Get().GetDataDir();
    }
    wxFileName fnHomeDir(homeDir, "");

    //    // Set the standard path with the new data dir
    //    clStandardPaths::Get().SetDataDir(fnHomeDir.GetPath());

    // try to locate the menu/rc.xrc file
    wxFileName fn(homeDir + wxT("/rc"), MENU_XRC);
    if (!fn.FileExists()) {
        // we got wrong home directory
        wxFileName appFn(wxAppBase::argv[0]);
        homeDir = appFn.GetPath();
    }

    if (fnHomeDir.IsRelative()) {
        fnHomeDir.MakeAbsolute();
        homeDir = fnHomeDir.GetPath();
    }

    ManagerST::Get()->SetInstallDir(homeDir);
#endif

    // Use our persistence manager (which uses wxFileConfig instead of the registry...)
    m_persistenceManager = std::make_unique<clPersistenceManager>();
    wxPersistenceManager::Set(*m_persistenceManager);

    // Make sure we have an instance if the keyboard manager allocated before we create the main frame class
    // (the keyboard manager needs to connect to the main frame events)
    clKeyboardManager::Get();
    PluginManager::Get();
    ManagerST::Get()->SetOriginalCwd(wxGetCwd());
    ::wxSetWorkingDirectory(homeDir);
    // Load all of the XRC files that will be used. You can put everything
    // into one giant XRC file if you wanted, but then they become more
    // difficult to manage, and harder to reuse in later projects.
    // The menubar
    if (!wxXmlResource::Get()->Load(DoFindMenuFile(ManagerST::Get()->GetInstallDir())))
        return false;

    // keep the startup directory
    ManagerST::Get()->SetStartupDirectory(::wxGetCwd());

    // set the performance output file name
    PERF_OUTPUT(wxString::Format(wxT("%s/codelite.perf"), wxGetCwd().c_str()).mb_str(wxConvUTF8));

    // Initialize the configuration file locater
    ConfFileLocator::Instance()->Initialize(ManagerST::Get()->GetInstallDir(), ManagerST::Get()->GetStartupDirectory());

    // set the CTAGS_REPLACEMENT environment variable
    wxFileName ctagsReplacements(clStandardPaths::Get().GetUserDataDir(), "ctags.replacements");
    wxSetEnv(wxT("CTAGS_REPLACEMENTS"), ctagsReplacements.GetFullPath());

// read the last frame size from the configuration file
// Initialise editor configuration files
#ifdef __WXMSW__
    {
        wxLogNull noLog;
        wxFileName::Mkdir(clStandardPaths::Get().GetUserDataDir(), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    }
#endif

    clSystemSettings::Get(); // Initialise the custom settings _before_ we start constructing the main frame

    Manager* mgr = ManagerST::Get();
    EditorConfig* cfg = EditorConfigST::Get();
    cfg->SetInstallDir(mgr->GetInstallDir());

    // Update CodeLite revision and Version
    wxString strVersion = CODELITE_VERSION_STRING;
    cfg->Init(strVersion, wxT("2.0.2"));
    if (!cfg->Load()) {
        clERROR() << "Failed to load configuration file: config/codelite.xml. Working directory:" << wxGetCwd() << endl;
        return false;
    }

#if defined(__WXGTK__) || defined(__WXMAC__)
    // With --stdout, the log goes to stdout: do not redirect it to a file
    bool redirect = clConfig::Get().Read(kConfigRedirectLogOutput, true) && !FileLogger::IsLogToStdout();
    if (redirect) {
        // Redirect stdout/error to a file
        wxFileName stdout_err(clStandardPaths::Get().GetUserDataDir(), "codelite-stdout-stderr.log");
        FILE* new_stdout = ::freopen(stdout_err.GetFullPath().mb_str(wxConvISO8859_1).data(), "a+b", stdout);
        FILE* new_stderr = ::freopen(stdout_err.GetFullPath().mb_str(wxConvISO8859_1).data(), "a+b", stderr);
        wxUnusedVar(new_stderr);
        wxUnusedVar(new_stdout);
    }
#endif

    //---------------------------------------------------------
    // Set environment variable for CodeLiteDir (make it first
    // on the list so it can be used by other variables)
    //---------------------------------------------------------
    EnvVarList vars;
    EnvironmentConfig::Instance()->Load();
    EnvironmentConfig::Instance()->ReadObject(wxT("Variables"), &vars);

    vars.InsertVariable(wxT("Default"), wxT("CodeLiteDir"), ManagerST::Get()->GetInstallDir());
    EnvironmentConfig::Instance()->WriteObject(wxT("Variables"), &vars);

    //---------------------------------------------------------

#ifdef __WXMSW__

    // Read registry values
    MSWReadRegistry();

#endif

    // Set up the locale if appropriate
    if (EditorConfigST::Get()->GetOptions()->GetUseLocale()) {
        int preferredLocale = wxLANGUAGE_ENGLISH;
        // The locale had to be saved as the canonical locale name, as the wxLanguage enum wasn't consistent between wx
        // versions
        wxString preferredLocalename = EditorConfigST::Get()->GetOptions()->GetPreferredLocale();
        if (!preferredLocalename.IsEmpty()) {
            wxString localeToFind = preferredLocalename.BeforeFirst(':');
            if (localeToFind.IsEmpty()) {
                localeToFind << preferredLocalename;
            }
            const wxLanguageInfo* info = wxLocale::FindLanguageInfo(localeToFind);
            if (info) {
                preferredLocale = info->Language;
                if (preferredLocale == wxLANGUAGE_UNKNOWN) {
                    preferredLocale = wxLANGUAGE_ENGLISH;
                }
            }
        }

#if defined(__WXGTK__)
        // Cater for a --prefix= build. This gets added automatically to the search path for catalogues.
        // So hack in the standard ones too, otherwise wxstd.mo will be missed
        wxLocale::AddCatalogLookupPathPrefix(wxT("/usr/share/locale"));
        wxLocale::AddCatalogLookupPathPrefix(wxT("/usr/local/share/locale"));

#elif defined(__WXMSW__)
        wxLocale::AddCatalogLookupPathPrefix(clStandardPaths::Get().GetInstallDir() + wxT("\\share\\locale"));
#endif

        // This has to be done before the catalogues are added, as otherwise the wrong one (or none) will be found
        m_locale.Init(preferredLocale);

        bool codelitemo_found = m_locale.AddCatalog(wxT("codelite"));
        if (!codelitemo_found) {
            m_locale.AddCatalog(wxT("CodeLite")); // Hedge bets re our spelling
        }

        if (!codelitemo_found) {
            // I wanted to 'un-init' the locale if no translations were found
            // as otherwise, in a RTL locale, menus, dialogs etc will be displayed RTL, in English...
            // However I couldn't find a way to do this
        }
    } else {
        // For proper encoding handling by system libraries it's needed to initialize locale even if UI translation is
        // turned off
        m_locale.Init(wxLANGUAGE_ENGLISH, wxLOCALE_DONT_LOAD_DEFAULT);
    }

// Append the binary's dir to $PATH. This makes codelite-cc available even for a --prefix= installation
#if defined(__WXMSW__)
    wxChar pathsep(wxT(';'));
#else
    wxChar pathsep(wxT(':'));
#endif
    wxString oldpath;
    wxGetEnv(wxT("PATH"), &oldpath);
    wxFileName execfpath(clStandardPaths::Get().GetExecutablePath());
    wxSetEnv(wxT("PATH"), oldpath + pathsep + execfpath.GetPath());
    wxString newpath;
    wxGetEnv(wxT("PATH"), &newpath);

    // If running under Cygwin terminal, adjust the environment variables
    AdjustPathForCygwinIfNeeded();

    // If running under Cygwin terminal, adjust the environment variables
    AdjustPathForMSYSIfNeeded();

    // Ensure that FileUtils::RealPath handling is setup according to config
    FileUtils::RealPathSetModeResolveSymlinks(clConfig::Get().Read(kRealPathResolveSymlinks, true));

    // Make sure that the colours and fonts manager is instantiated
    ColoursAndFontsManager::Get().Load();

    // Initialise CTags
    CTags::Initialise();

    // Create the main application window
    clMainFrame::Initialize((m_parser.GetParamCount() == 0) && !IsStartedInDebuggerMode());
    m_pMainFrame = clMainFrame::Get();
    m_pMainFrame->Show(TRUE);
    SetTopWindow(m_pMainFrame);

    // Especially with the OutputView open, CodeLite was consuming 50% of a cpu, mostly in updateui
    // The next line limits the frequency of UpdateUI events to every 100ms
#ifdef __WXGTK__
    wxUpdateUIEvent::SetUpdateInterval(500);
#elif defined(__WXMSW__)
    wxUpdateUIEvent::SetUpdateInterval(100);
#endif

    // don't show the tooltip too fast
    wxToolTip::SetDelay(500);
    wxToolTip::SetReshow(500);

    StackWalker::Initialise();
    return TRUE;
}

void CodeLiteApp::ProcessCommandLineParams()
{
    long lineNumber(0);
    m_parser.Found(wxT("l"), &lineNumber);
    if (lineNumber > 0) {
        lineNumber--;
    } else {
        lineNumber = 0;
    }

    if (!IsStartedInDebuggerMode()) {
        for (size_t i = 0; i < m_parser.GetParamCount(); i++) {
            OpenItem(m_parser.GetParam(i), lineNumber);
        }
    }
}

int CodeLiteApp::OnExit()
{
    StackWalker::Shutdown();
    return 0;
}

bool CodeLiteApp::CopySettings(const wxString& destDir, wxString& installPath)
{
    wxLogNull noLog;

    ///////////////////////////////////////////////////////////////////////////////////////////
    // copy new settings from the global installation location which is currently located at
    // /usr/local/share/codelite/ (Linux) or at codelite.app/Contents/SharedSupport
    ///////////////////////////////////////////////////////////////////////////////////////////
    FileUtils::CopyDir(installPath + wxT("/templates/"), destDir + wxT("/templates/"));
    massCopy(installPath + wxT("/images/"), wxT("*.png"), destDir + wxT("/images/"));
    return true;
}

void CodeLiteApp::OnFatalException()
{
#if wxUSE_STACKWALKER
    StackWalker::Dump({"CODELITE CRASHED"}, true);
    wxAppBase::ExitMainLoop();
#endif
}

bool CodeLiteApp::IsSingleInstance(const wxCmdLineParser& m_parser)
{
    // check for single instance
    if (clConfig::Get().Read(kConfigSingleInstance, false)) {
        wxString name = wxString::Format(wxT("CodeLite-%s"), wxGetUserId().c_str());

        wxString path;
#ifndef __WXMSW__
        path = "/tmp";
#endif
        m_singleInstance = new wxSingleInstanceChecker(name, path);
        if (m_singleInstance->IsAnotherRunning()) {
            // prepare commands file for the running instance
            wxArrayString files;
            for (size_t i = 0; i < m_parser.GetParamCount(); i++) {
                wxString argument = m_parser.GetParam(i);

                // convert to full path and open it
                wxFileName fn(argument);
                fn.MakeAbsolute();
                files.Add(fn.GetFullPath());
            }

            try {
                // Send the request
                clSocketClient client;
                bool dummy;
                client.ConnectRemote("127.0.0.1", SINGLE_INSTANCE_PORT, dummy);

                JSON json(JsonType::Object);
                json.toElement().addProperty("args", files);

                long lineNumber(0);
                m_parser.Found(wxT("l"), &lineNumber);
                json.toElement().addProperty("lineno", lineNumber);

                client.WriteMessage(json.toElement().format());
                return false;

            } catch (const clSocketException& e) {
                clERROR() << "Failed to send single instance request" << e.what() << endl;
            }
        }
    }
    return true;
}

#ifdef __WXMAC__
void CodeLiteApp::MacOpenFile(const wxString& fileName)
{
    switch (FileExtManager::GetType(fileName)) {
    case FileExtManager::TypeWorkspace:
        ManagerST::Get()->OpenWorkspace(fileName);
        break;
    default:
        clMainFrame::Get()->GetMainBook()->OpenFile(fileName);
        break;
    }
}
#endif

void CodeLiteApp::MSWReadRegistry()
{
#ifdef __WXMSW__

    EnvVarList vars;
    EnvironmentConfig::Instance()->Load();
    EnvironmentConfig::Instance()->ReadObject(wxT("Variables"), &vars);

    /////////////////////////////////////////////////////////////////
    // New way of registry:
    // Read the registry INI file
    /////////////////////////////////////////////////////////////////

    // Update PATH environment variable with the install directory and
    // MinGW default installation (if exists)
    wxString pathEnv;
    wxGetEnv(wxT("PATH"), &pathEnv);

    wxString codeliteInstallDir;
    codeliteInstallDir << ManagerST::Get()->GetInstallDir() << wxT(";");
    pathEnv.Prepend(codeliteInstallDir);

    // Load the registry file
    wxString iniFile;
    iniFile << ManagerST::Get()->GetInstallDir() << wxFileName::GetPathSeparator() << wxT("registry.ini");

    if (wxFileName::FileExists(iniFile)) {
        clRegistry::SetFilename(iniFile);
        clRegistry registry;

        m_parserPaths.Clear();
        wxString strWx, strMingw, strUnitTestPP;
        // registry.Read(wxT("wx"),         strWx);
        registry.Read(wxT("mingw"), strMingw);
        registry.Read(wxT("unittestpp"), strUnitTestPP);

        // Support for wxWidgets
        if (strWx.IsEmpty() == false) {
            // we have WX installed on this machine, set the path of WXWIN & WXCFG to point to it
            EnvMap envs = vars.GetVariables(wxT("Default"), false, wxEmptyString, wxEmptyString);

            if (!envs.Contains(wxT("WXWIN"))) {
                vars.AddVariable(wxT("Default"), wxT("WXWIN"), strWx);
                vars.AddVariable(wxT("Default"), wxT("PATH"), wxT("$(WXWIN)\\lib\\gcc_dll;$(PATH)"));
            }

            if (!envs.Contains(wxT("WXCFG")))
                vars.AddVariable(wxT("Default"), wxT("WXCFG"), wxT("gcc_dll\\mswu"));

            EnvironmentConfig::Instance()->WriteObject(wxT("Variables"), &vars);
            wxSetEnv(wxT("WX_INCL_HOME"), strWx + wxT("\\include"));
        }

        // Support for UnitTest++
        if (strUnitTestPP.IsEmpty() == false) {
            // we have UnitTest++ installed on this machine
            EnvMap envs = vars.GetVariables(wxT("Default"), false, wxEmptyString, wxEmptyString);

            if (!envs.Contains(wxT("UNIT_TEST_PP_SRC_DIR"))) {
                vars.AddVariable(wxT("Default"), wxT("UNIT_TEST_PP_SRC_DIR"), strUnitTestPP);
            }

            EnvironmentConfig::Instance()->WriteObject(wxT("Variables"), &vars);
        }

        // Support for MinGW
        if (strMingw.IsEmpty() == false) {
            // Make sure that CodeLite's MinGW comes first before any other
            // MinGW installation that might exist on the machine
            strMingw << wxFileName::GetPathSeparator() << wxT("bin;");
            pathEnv.Prepend(strMingw);
        }
        wxSetEnv(wxT("PATH"), pathEnv);
    }
#endif
}

wxString CodeLiteApp::DoFindMenuFile(const wxString& installDirectory)
{
    wxFileName menu_xrc{installDirectory, MENU_XRC};
    menu_xrc.AppendDir("rc");
    return menu_xrc.GetFullPath();
}

void CodeLiteApp::DoCopyGdbPrinters()
{
    wxFileName printersInstallDir;
#ifdef __WXGTK__
    printersInstallDir = wxFileName(wxString(INSTALL_DIR, wxConvUTF8), "gdb_printers");
#else
    printersInstallDir = wxFileName(clStandardPaths::Get().GetDataDir(), "gdb_printers");
#endif

    // copy the files to ~/.codelite/gdb_printers
    wxLogNull nolog;
    wxFileName targetDir(clStandardPaths::Get().GetUserDataDir(), "gdb_printers");
    ::wxMkdir(targetDir.GetFullPath());
    FileUtils::CopyDir(printersInstallDir.GetFullPath(), targetDir.GetFullPath());
}

void CodeLiteApp::AdjustPathForCygwinIfNeeded()
{
#ifdef __WXMSW__
    clDEBUG() << "AdjustPathForCygwinIfNeeded called" << endl;
    if (!::clIsCygwinEnvironment()) {
        clDEBUG() << "Not running under Cygwin - nothing be done" << endl;
        return;
    }

    clSYSTEM() << "Cygwin environment detected" << endl;

    wxString cygwinRootDir;
    CompilerLocatorCygwin cygwin;
    if (cygwin.Locate()) {
        // this will return the base folder for cygwin (e.g. D:\cygwin)
        cygwinRootDir = (*cygwin.GetCompilers().begin())->GetInstallationPath();
    }

    // Running under Cygwin
    // Adjust the PATH environment variable
    wxString pathEnv;
    ::wxGetEnv("PATH", &pathEnv);

    // Always add the default paths
    wxArrayString paths;
    if (!cygwinRootDir.IsEmpty()) {
        clSYSTEM() << "Cygwin root folder is:" << cygwinRootDir << endl;
        wxFileName cygwinBinFolder(cygwinRootDir, "");
        cygwinBinFolder.AppendDir("bin");
        paths.Add(cygwinBinFolder.GetPath());
    }

    paths.Add("/usr/local/bin");
    paths.Add("/usr/bin");
    paths.Add("/usr/sbin");
    paths.Add("/bin");
    paths.Add("/sbin");

    // Append the paths from the environment variables
    wxArrayString userPaths = ::wxStringTokenize(pathEnv, ";", wxTOKEN_STRTOK);
    paths.insert(paths.end(), userPaths.begin(), userPaths.end());

    wxString fixedPath;
    for (size_t i = 0; i < paths.GetCount(); ++i) {
        wxString& curpath = paths.Item(i);
        static wxRegEx reCygdrive("/cygdrive/([A-Za-z])");
        if (reCygdrive.Matches(curpath)) {
            // Get the drive letter
            wxString volume = reCygdrive.GetMatch(curpath, 1);
            volume << ":";
            reCygdrive.Replace(&curpath, volume);
        }

        fixedPath << curpath << ";";
    }

    clDEBUG() << "Setting PATH environment variable to:" << fixedPath << endl;
    ::wxSetEnv("PATH", fixedPath);
#endif
}

void CodeLiteApp::AdjustPathForMSYSIfNeeded()
{
#ifdef __WXMSW__
    clDEBUG() << "AdjustPathForMSYSIfNeeded called" << endl;
    if (!::clIsMSYSEnvironment()) {
        clDEBUG() << "Not running under MSYS - nothing be done" << endl;
        return;
    }

    clSYSTEM() << "MSYS environment detected" << endl;

    // Running under Cygwin
    // Adjust the PATH environment variable
    wxString pathEnv;
    ::wxGetEnv("PATH", &pathEnv);

    // Always add the default paths
    wxArrayString paths;

    wxString rootDir = "/"; // Default
    // determine the base root of the MSYS installation
    wxString msysRoot = ProcUtils::SafeExecuteCommand("sh -c 'cd / && pwd -W'");
    if (!msysRoot.IsEmpty()) {
        clSYSTEM() << "MSYS Root folder is set to:" << msysRoot << endl;
        msysRoot.Trim().Trim(false);
        rootDir.Clear();
        rootDir << msysRoot << "/";
    }

    paths.Add(rootDir + "usr/local/bin");
    paths.Add(rootDir + "usr/bin");
    paths.Add(rootDir + "usr/sbin");
    paths.Add(rootDir + "bin");
    paths.Add(rootDir + "sbin");

    // Append the paths from the environment variables
    wxArrayString userPaths = ::wxStringTokenize(pathEnv, ";", wxTOKEN_STRTOK);
    paths.insert(paths.end(), userPaths.begin(), userPaths.end());

    wxString fixedPath = ::wxJoin(paths, ';');
    clDEBUG() << "Setting PATH environment variable to:" << fixedPath << endl;
    ::wxSetEnv("PATH", fixedPath);
#endif
}

void CodeLiteApp::PrintUsage(const wxCmdLineParser& m_parser)
{
#ifdef __WXMSW__
    m_parser.Usage();
#else
    wxString usageString = m_parser.GetUsageString();
    std::cout << usageString.mb_str(wxConvUTF8).data() << std::endl;
#endif
}

void CodeLiteApp::OpenFolder(const wxString& path)
{
    wxArrayString files;
    if (wxDir::GetAllFiles(path, &files, "*.workspace", wxDIR_FILES) == 1) {
        ManagerST::Get()->OpenWorkspace(files.Item(0));
    } else {
        clMainFrame::Get()->GetFileExplorer()->OpenFolder(path);
        clMainFrame::Get()->GetWorkspacePane()->SelectTab(_("Explorer"));
    }
}

void CodeLiteApp::OpenFile(const wxString& path, long lineNumber)
{
    wxFileName fn{path};
    if (fn.GetExt() == wxT("workspace")) {
        // Fire an event to open the workspace.
        wxCommandEvent eventOpenWorkspace{wxEVT_MENU, XRCID("switch_to_workspace")};
        eventOpenWorkspace.SetString(fn.GetFullPath());
        GetTopWindow()->GetEventHandler()->AddPendingEvent(eventOpenWorkspace);
    } else {
        clMainFrame::Get()->GetMainBook()->OpenFile(fn.GetFullPath(), wxEmptyString, lineNumber);
    }
}

void CodeLiteApp::OpenItem(const wxString& path, long lineNumber)
{
    // convert to full path and open it
    if (path == ".") {
        // Open the current folder
        OpenFolder(ManagerST::Get()->GetOriginalCwd());
    } else {
        wxFileName fn(path);
        fn.MakeAbsolute(ManagerST::Get()->GetOriginalCwd());
        if (wxFileName::DirExists(fn.GetFullPath())) {
            OpenFolder(fn.GetFullPath());

        } else {
            OpenFile(fn.GetFullPath(), lineNumber);
        }
    }
}

// Restart related code
bool CodeLiteApp::m_restartCodeLite = false;
wxString CodeLiteApp::m_restartCommand;
wxString CodeLiteApp::m_restartWD;

void CodeLiteApp::FinalizeShutdown()
{
    clDEBUG() << "Finalizing shutdown..." << endl;

    EditorConfigST::Free();
    ConfFileLocator::Release();

    // flush any saved changes to the configuration file
    clConfig::Get().Save();
    if (m_restartCodeLite) {
        // Execute new CodeLite instance
        if (!m_restartWD.empty()) {
            ::wxSetWorkingDirectory(m_restartWD);
        }
        clSYSTEM() << "Restarting CodeLite:" << GetRestartCommand() << endl;
        ::wxExecute(GetRestartCommand(), wxEXEC_ASYNC | wxEXEC_MAKE_GROUP_LEADER);
    }

    // Delete the temp folder
    wxFileName::Rmdir(clStandardPaths::Get().GetTempDir(), wxPATH_RMDIR_RECURSIVE);
    clDEBUG() << "Finalizing shutdown...success" << endl;
}
