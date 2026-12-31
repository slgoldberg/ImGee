// ============================================================================
// ImGui Contrib Widgets: File Picker Combo & In-Cockpit File Dialog (imgui_file_dialog.h)
// ----------------------------------------------------------------------------
// Author: Steven L. Goldberg (@slgoldberg)
// License: BSD 3-Clause (see LICENSE / ImgWindow license terms)
//
// Standalone C++11 and Lua file selection widgets for Dear ImGui.
// Features:
// - Universal C++11 Standard: Uses native POSIX (opendir/readdir) on macOS/Linux
//   and native Win32 (FindFirstFileW/FindNextFileW) on Windows.
// - Zero pipe/cmd.exe execution: Completely eliminates Windows io.popen() console
//   flashing, deadlocks, and process-spawning overhead.
// - In-Cockpit Modal Dialog: Renders inside the simulation viewport; safe for VR,
//   does not block the X-Plane main rendering thread or stall graphics drivers.
// - FilePickerCombo: Lightweight inline toolbar dropdown for quick file switching.
// - OpenFileDialog & SaveFileDialog: Full modal browser with breadcrumb navigation,
//   live search filter, file size formatting, and extension enforcement.
// ============================================================================

#pragma once

#if !defined(IMGEE_DISABLE_WIDGETS) && \
    !defined(IMGEE_DISABLE_FILE_DIALOG) && \
    !defined(IMGEE_DISABLE_FILE_PICKER) && \
    !defined(CONTRIB_DISABLE_FILE_DIALOG) && \
    !defined(CONTRIB_DISABLE_FILE_PICKER) && \
    !defined(IMGUI_CONTRIB_DISABLE_FILE_DIALOG) && \
    !defined(IMGUI_CONTRIB_DISABLE_FILE_PICKER) && \
    !defined(IMGUI_DISABLE_CONTRIB_FILE_DIALOG) && \
    !defined(IMGUI_DISABLE_FILE_DIALOG)

#ifndef IMGUI_FILE_DIALOG_H
#define IMGUI_FILE_DIALOG_H
#define IMGEE_FILE_DIALOG_OPTIONS_DEFINED 1

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#endif

#include "imgui.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdint>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#else
    #include <dirent.h>
    #include <sys/stat.h>
    #include <unistd.h>
#endif

namespace ImGui {

    struct FileDialogItem {
        std::string name;
        std::string full_path;
        bool        is_directory = false;
        uint64_t    size_bytes   = 0;
    };

    struct FileDialogEntryStyle {
        bool        is_bundle   = false; // Directory treated as an atomic selectable item (click selects, double-click confirms; never descends)
        bool        disabled    = false; // Dimmed & non-selectable/non-confirmable (e.g. already installed/active)
        std::string tag_label;           // Optional leading tag (e.g. "[ADDON]", "[APP]"; defaults to "[PKG]" when is_bundle)
        std::string status_note;         // Optional right-aligned muted note (replaces byte size, e.g. "Add-on" or "In Scripts/")
    };

    typedef void (*FileDialogClassifyEntryFn)(const FileDialogItem& item, FileDialogEntryStyle& out_style, void* user_data);
    typedef void (*FileDialogExtraFooterFn)(const char* current_dir, const char* selected_path, bool is_bundle, void* user_data);

    struct FileDialogOptions {
        const char*               starting_dir             = ".";
        const char*               extensions               = nullptr;
        const char*               confirm_label            = "Open";
        bool                      restrict_to_starting_dir = false;

        // Optional secondary confirm button beside primary confirm (e.g. "Move to Scripts/ & Run").
        // Sets *out_action_index = 1 on secondary click, 0 on primary confirm / Enter / double-click.
        const char*               secondary_confirm_label  = nullptr;
        int*                      out_action_index         = nullptr;

        // Optional per-entry classifier (evaluated once during directory scan and cached -- zero per-frame disk I/O).
        FileDialogClassifyEntryFn classify_entry_fn        = nullptr;
        void*                     classify_user_data       = nullptr;

        // Optional custom footer hook (drawn between file list separator and File: action bar).
        FileDialogExtraFooterFn   extra_footer_fn          = nullptr;
        void*                     extra_footer_user_data   = nullptr;
        float                     extra_footer_height      = 0.0f; // 0 = auto 1 FrameHeightWithSpacing when hook is set
    };

    namespace Detail {

        // Locale-independent ASCII-only lowercase helpers (never mutate UTF-8 multi-byte sequences)
        inline char ToLowerAsciiChar(char c) {
            const unsigned char uc = static_cast<unsigned char>(c);
            return (uc >= 'A' && uc <= 'Z') ? static_cast<char>(uc + ('a' - 'A')) : c;
        }

        inline std::string ToLowerAscii(const std::string& s) {
            std::string out = s;
            for (size_t i = 0; i < out.size(); ++i) {
                out[i] = ToLowerAsciiChar(out[i]);
            }
            return out;
        }

        inline bool IsWindowsDrivePrefix(const std::string& p) {
            return p.size() >= 2 &&
                   std::isalpha(static_cast<unsigned char>(p[0])) != 0 &&
                   p[1] == ':';
        }

        inline bool IsAbsolutePath(const std::string& p) {
            if (p.empty()) return false;
            if (p[0] == '/' || p[0] == '\\') return true;
            return IsWindowsDrivePrefix(p);
        }

        inline std::string JoinPath(const std::string& dir, const std::string& leaf) {
            if (dir.empty() || dir == ".") return leaf;
            if (leaf.empty()) return dir;
            if (dir.back() == '/') return dir + leaf;
            return dir + "/" + leaf;
        }

        inline std::string NormalizePath(const std::string& path) {
            std::string result = path;
            for (char& c : result) {
                if (c == '\\') c = '/';
            }
            if (result.empty()) return ".";
            // Preserve Windows drive root "G:/" (and normalize bare "G:" -> "G:/")
            if (IsWindowsDrivePrefix(result)) {
                if (result.size() == 2) {
                    return result + "/";
                }
                while (result.size() > 3 && result.back() == '/') {
                    result.pop_back();
                }
                return result;
            }
            while (result.size() > 1 && result.back() == '/') {
                result.pop_back();
            }
            return result.empty() ? "." : result;
        }

        inline std::string GetParentDirectory(const std::string& path) {
            std::string norm = NormalizePath(path);
            if (norm == "/") return "/";
            if (IsWindowsDrivePrefix(norm) && norm.size() == 3 && norm[2] == '/') {
                return norm;
            }
            size_t slash = norm.find_last_of('/');
            if (slash == std::string::npos) return ".";
            if (slash == 0) return "/";
            if (slash == 2 && IsWindowsDrivePrefix(norm)) {
                return norm.substr(0, 3);
            }
            return norm.substr(0, slash);
        }

        inline void SplitParentAndName(const std::string& path, std::string& out_parent, std::string& out_name) {
            std::string norm = NormalizePath(path);
            size_t slash = norm.find_last_of('/');
            if (slash == std::string::npos) {
                out_parent = ".";
                out_name   = norm;
                return;
            }
            if (slash == 0) {
                out_parent = "/";
                out_name   = norm.substr(1);
                return;
            }
            if (slash == 2 && IsWindowsDrivePrefix(norm)) {
                out_parent = norm.substr(0, 3);
                out_name   = norm.substr(3);
                return;
            }
            out_parent = norm.substr(0, slash);
            out_name   = norm.substr(slash + 1);
        }

        inline std::string GetUserHomeDir() {
#if defined(_WIN32)
            char buf[1024];
            DWORD n = GetEnvironmentVariableA("USERPROFILE", buf, static_cast<DWORD>(sizeof(buf)));
            if (n > 0 && n < sizeof(buf)) {
                return NormalizePath(std::string(buf, static_cast<size_t>(n)));
            }
            char drv[64];
            char hpath[1024];
            DWORD nd = GetEnvironmentVariableA("HOMEDRIVE", drv, static_cast<DWORD>(sizeof(drv)));
            DWORD np = GetEnvironmentVariableA("HOMEPATH", hpath, static_cast<DWORD>(sizeof(hpath)));
            if (nd > 0 && nd < sizeof(drv) && np > 0 && np < sizeof(hpath)) {
                return NormalizePath(std::string(drv, static_cast<size_t>(nd)) +
                                     std::string(hpath, static_cast<size_t>(np)));
            }
            DWORD nh = GetEnvironmentVariableA("HOME", buf, static_cast<DWORD>(sizeof(buf)));
            if (nh > 0 && nh < sizeof(buf)) {
                return NormalizePath(std::string(buf, static_cast<size_t>(nh)));
            }
            return std::string();
#else
            const char* home = std::getenv("HOME");
            return (home && home[0] != '\0') ? NormalizePath(home) : std::string();
#endif
        }

        inline std::string GetCurrentWorkingDir() {
#if defined(_WIN32)
            DWORD needed = GetCurrentDirectoryW(0, NULL);
            if (needed == 0) return ".";
            std::vector<wchar_t> wbuf(static_cast<size_t>(needed));
            DWORD written = GetCurrentDirectoryW(needed, wbuf.data());
            if (written == 0) return ".";
            int nlen = WideCharToMultiByte(CP_UTF8, 0, wbuf.data(), -1, NULL, 0, NULL, NULL);
            if (nlen <= 0) return ".";
            std::vector<char> nbuf(static_cast<size_t>(nlen));
            WideCharToMultiByte(CP_UTF8, 0, wbuf.data(), -1, nbuf.data(), nlen, NULL, NULL);
            return NormalizePath(nbuf.data());
#else
            char buf[4096];
            if (getcwd(buf, sizeof(buf)) != NULL) {
                return NormalizePath(buf);
            }
            return ".";
#endif
        }

        inline bool PathCharEqual(char a, char b) {
#if defined(_WIN32)
            return ToLowerAsciiChar(a) == ToLowerAsciiChar(b);
#else
            return a == b;
#endif
        }

        // Normalizes slashes and lexically collapses '.' / '..' segments (no '~' expansion).
        // Returns "" for empty input, "/" or "G:/" for roots, or normalized path without trailing '/'.
        inline std::string NormalizeLexicalPath(const std::string& raw) {
            if (raw.empty()) return std::string();
            std::string p = raw;
            for (char& c : p) {
                if (c == '\\') c = '/';
            }

            std::string root;
            size_t pos = 0;
            if (IsWindowsDrivePrefix(p)) {
                root = p.substr(0, 2) + "/";
                pos = 2;
                while (pos < p.size() && p[pos] == '/') ++pos;
            } else if (!p.empty() && p[0] == '/') {
                root = "/";
                pos = 1;
                while (pos < p.size() && p[pos] == '/') ++pos;
            }

            std::vector<std::string> segs;
            while (pos < p.size()) {
                size_t slash = p.find('/', pos);
                size_t seg_end = (slash == std::string::npos) ? p.size() : slash;
                std::string seg = p.substr(pos, seg_end - pos);
                if (!seg.empty() && seg != ".") {
                    if (seg == "..") {
                        if (!segs.empty() && segs.back() != "..") {
                            segs.pop_back();
                        } else if (root.empty()) {
                            segs.push_back("..");
                        }
                    } else {
                        segs.push_back(std::move(seg));
                    }
                }
                if (slash == std::string::npos) break;
                pos = slash + 1;
            }

            if (!root.empty()) {
                std::string out = root;
                for (size_t i = 0; i < segs.size(); ++i) {
                    if (i > 0) out.push_back('/');
                    out += segs[i];
                }
                return out;
            }
            if (segs.empty()) return ".";
            std::string out;
            for (size_t i = 0; i < segs.size(); ++i) {
                if (i > 0) out.push_back('/');
                out += segs[i];
            }
            return out;
        }

        inline bool IsSameNormalizedPath(const std::string& a, const std::string& b) {
            std::string na = NormalizeLexicalPath(a);
            std::string nb = NormalizeLexicalPath(b);
            if (na.size() != nb.size()) return false;
            for (size_t i = 0; i < na.size(); ++i) {
                if (!PathCharEqual(na[i], nb[i])) return false;
            }
            return true;
        }

        // Returns true iff 'candidate' equals 'root' or lies strictly underneath 'root'
        // on an exact path-segment boundary (so "/foo/prefs_evil" never matches "/foo/prefs").
        inline bool IsPathWithinRoot(const std::string& candidate, const std::string& root) {
            std::string c = NormalizeLexicalPath(candidate);
            std::string r = NormalizeLexicalPath(root);
            if (c.empty() || r.empty()) return false;

            if (r == "/") {
                return !c.empty() && c[0] == '/';
            }
            if (r.size() == 3 && IsWindowsDrivePrefix(r) && r[2] == '/') {
                return c.size() >= 3 && PathCharEqual(c[0], r[0]) && c[1] == ':' && c[2] == '/';
            }
            if (r == ".") {
                if (c == ".") return true;
                if (IsAbsolutePath(c)) return false;
                if (c == ".." || (c.size() >= 3 && c[0] == '.' && c[1] == '.' && c[2] == '/')) return false;
                return true;
            }

            if (c.size() < r.size()) return false;
            for (size_t i = 0; i < r.size(); ++i) {
                if (!PathCharEqual(c[i], r[i])) return false;
            }
            return (c.size() == r.size()) || (c[r.size()] == '/');
        }

        // Strict single-filename validator shared by OpenFileDialog and SaveFileDialog.
        // Trims surrounding ASCII whitespace; rejects empty names, ".", "..", path separators,
        // ASCII control chars (< 0x20 or 0x7F), and cross-platform illegal filename chars.
        inline bool ValidateDialogFilename(const std::string& raw,
                                           std::string& out_clean,
                                           std::string& out_error) {
            out_clean.clear();
            out_error.clear();

            size_t first = 0;
            while (first < raw.size() && std::isspace(static_cast<unsigned char>(raw[first]))) {
                ++first;
            }
            size_t last = raw.size();
            while (last > first && std::isspace(static_cast<unsigned char>(raw[last - 1]))) {
                --last;
            }
            if (first >= last) {
                out_error = "Please enter a filename.";
                return false;
            }

            std::string clean = raw.substr(first, last - first);
            if (clean == "." || clean == "..") {
                out_error = "Invalid filename.";
                return false;
            }

            for (char c : clean) {
                const unsigned char uc = static_cast<unsigned char>(c);
                if (c == '/' || c == '\\') {
                    out_error = "Filename cannot contain path separators (use / to jump directories).";
                    return false;
                }
                if (uc < 0x20 || uc == 0x7F) {
                    out_error = "Filename contains invalid control characters.";
                    return false;
                }
                if (c == '<' || c == '>' || c == ':' || c == '"' || c == '|' || c == '?' || c == '*') {
                    out_error = "Filename contains invalid characters (< > : \" | ? *).";
                    return false;
                }
            }

            out_clean = std::move(clean);
            return true;
        }

        // Trims whitespace, converts '\' -> '/', expands leading '~' or '~/',
        // resolves relative paths against base_dir, and normalizes '.' / '..'
        // while preserving POSIX '/' and Windows drive roots like 'G:/'.
        inline std::string ResolveGotoPathString(const std::string& raw_input,
                                                 const std::string& base_dir,
                                                 const char* home_override = nullptr) {
            size_t first = 0;
            while (first < raw_input.size() && std::isspace(static_cast<unsigned char>(raw_input[first]))) {
                ++first;
            }
            size_t last = raw_input.size();
            while (last > first && std::isspace(static_cast<unsigned char>(raw_input[last - 1]))) {
                --last;
            }
            if (first >= last) return std::string();

            std::string p = raw_input.substr(first, last - first);
            for (char& c : p) {
                if (c == '\\') c = '/';
            }

            // Expand leading '~' or '~/'
            if (p == "~" || (p.size() >= 2 && p[0] == '~' && p[1] == '/')) {
                std::string home = (home_override && home_override[0] != '\0')
                    ? NormalizePath(home_override)
                    : GetUserHomeDir();
                if (!home.empty()) {
                    if (p.size() == 1) {
                        p = home;
                    } else {
                        p = JoinPath(home, p.substr(2));
                    }
                }
            }

            // Resolve relative paths against base_dir
            if (!IsAbsolutePath(p)) {
                std::string norm_base = NormalizePath(base_dir.empty() ? "." : base_dir);
                if (norm_base == ".") {
                    // keep relative
                } else {
                    p = JoinPath(norm_base, p);
                }
            }

            // Parse root prefix (POSIX '/' or Windows 'G:/')
            std::string root;
            size_t pos = 0;
            if (IsWindowsDrivePrefix(p)) {
                root = p.substr(0, 2) + "/";
                pos = 2;
                while (pos < p.size() && p[pos] == '/') ++pos;
            } else if (!p.empty() && p[0] == '/') {
                root = "/";
                pos = 1;
                while (pos < p.size() && p[pos] == '/') ++pos;
            }

            // Normalize '.' and '..' segments
            std::vector<std::string> segs;
            while (pos < p.size()) {
                size_t slash = p.find('/', pos);
                size_t seg_end = (slash == std::string::npos) ? p.size() : slash;
                std::string seg = p.substr(pos, seg_end - pos);
                if (!seg.empty() && seg != ".") {
                    if (seg == "..") {
                        if (!segs.empty() && segs.back() != "..") {
                            segs.pop_back();
                        } else if (root.empty()) {
                            segs.push_back("..");
                        }
                    } else {
                        segs.push_back(std::move(seg));
                    }
                }
                if (slash == std::string::npos) break;
                pos = slash + 1;
            }

            if (!root.empty()) {
                std::string out = root;
                for (size_t i = 0; i < segs.size(); ++i) {
                    if (i > 0) out.push_back('/');
                    out += segs[i];
                }
                return out;
            }
            if (segs.empty()) return ".";
            std::string out;
            for (size_t i = 0; i < segs.size(); ++i) {
                if (i > 0) out.push_back('/');
                out += segs[i];
            }
            return out;
        }

        inline bool IsEscapePressedCompat() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            return ImGui::IsKeyPressed(ImGuiKey_Escape, false);
#else
            return ImGui::IsKeyPressed(ImGui::GetKeyIndex(ImGuiKey_Escape), false);
#endif
        }

        inline bool IsSlashShortcutPressed() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            if (ImGui::IsKeyPressed(ImGuiKey_Slash, false)) return true;
#endif
            const ImGuiIO& io = ImGui::GetIO();
            for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
                if (io.InputQueueCharacters[i] == static_cast<ImWchar>('/')) {
                    return true;
                }
            }
            return false;
        }

        inline bool MatchesExtensionFilter(const std::string& filename, const std::string& filter) {
            if (filter.empty() || filter == "*.*" || filter == "*") return true;

            // Extract filename extension (ASCII lowercase, locale-independent)
            size_t dot = filename.find_last_of('.');
            if (dot == std::string::npos) return false;
            std::string ext = ToLowerAscii(filename.substr(dot));

            // Filter can be semicolon- or comma-separated, e.g. ".md;.txt;.lua"
            std::string lower_filter = ToLowerAscii(filter);

            size_t start = 0;
            while (start < lower_filter.size()) {
                size_t sep = lower_filter.find_first_of(";, ", start);
                size_t len = (sep == std::string::npos) ? (lower_filter.size() - start) : (sep - start);
                if (len > 0) {
                    std::string token = lower_filter.substr(start, len);
                    if (token.front() != '.') token = "." + token;
                    if (ext == token) return true;
                }
                if (sep == std::string::npos) break;
                start = sep + 1;
            }
            return false;
        }

        inline std::vector<FileDialogItem> ScanDirectory(const std::string& directory_path, const std::string& filter) {
            std::vector<FileDialogItem> entries;
            std::string dir = NormalizePath(directory_path);

#if defined(_WIN32)
            std::string search_mask = JoinPath(dir, "*");
            // Convert UTF-8 path to wide string for Windows Unicode API
            int wlen = MultiByteToWideChar(CP_UTF8, 0, search_mask.c_str(), -1, NULL, 0);
            if (wlen <= 0) return entries;
            std::vector<wchar_t> wmask(static_cast<size_t>(wlen));
            MultiByteToWideChar(CP_UTF8, 0, search_mask.c_str(), -1, wmask.data(), wlen);

            WIN32_FIND_DATAW fd;
            HANDLE hFind = FindFirstFileW(wmask.data(), &fd);
            if (hFind == INVALID_HANDLE_VALUE) return entries;

            do {
                // Convert back from wide to UTF-8
                int nlen = WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, NULL, 0, NULL, NULL);
                if (nlen <= 0) continue;
                std::vector<char> nbuf(static_cast<size_t>(nlen));
                WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, nbuf.data(), nlen, NULL, NULL);
                std::string fname = nbuf.data();

                if (fname == "." || fname == "..") continue;

                bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                if (!is_dir && !MatchesExtensionFilter(fname, filter)) {
                    continue;
                }

                FileDialogItem item;
                item.name = fname;
                item.full_path = JoinPath(dir, fname);
                item.is_directory = is_dir;
                item.size_bytes = is_dir ? 0 : (((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow);
                entries.push_back(item);
            } while (FindNextFileW(hFind, &fd));

            FindClose(hFind);
#else
            DIR* d = opendir(dir.c_str());
            if (!d) return entries;

            struct dirent* de;
            while ((de = readdir(d)) != NULL) {
                std::string fname = de->d_name;
                if (fname == "." || fname == "..") continue;

                std::string full = JoinPath(dir, fname);
                struct stat st;
                if (stat(full.c_str(), &st) != 0) continue;

                bool is_dir = S_ISDIR(st.st_mode);
                if (!is_dir && !MatchesExtensionFilter(fname, filter)) {
                    continue;
                }

                FileDialogItem item;
                item.name = fname;
                item.full_path = full;
                item.is_directory = is_dir;
                item.size_bytes = is_dir ? 0 : (uint64_t)st.st_size;
                entries.push_back(item);
            }
            closedir(d);
#endif

            // Sort: directories first (alphabetical), then files (alphabetical)
            std::sort(entries.begin(), entries.end(), [](const FileDialogItem& a, const FileDialogItem& b) {
                if (a.is_directory != b.is_directory) {
                    return a.is_directory > b.is_directory;
                }
                return a.name < b.name;
            });

            return entries;
        }

        inline std::string FormatFileSize(uint64_t bytes) {
            char buf[32];
            if (bytes < 1024) {
                snprintf(buf, sizeof(buf), "%u B", (unsigned int)bytes);
            } else if (bytes < 1024 * 1024) {
                snprintf(buf, sizeof(buf), "%.1f KB", (double)bytes / 1024.0);
            } else {
                snprintf(buf, sizeof(buf), "%.1f MB", (double)bytes / (1024.0 * 1024.0));
            }
            return std::string(buf);
        }

        inline bool FileExists(const std::string& path) {
#if defined(_WIN32)
            int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
            if (wlen <= 0) return false;
            std::vector<wchar_t> wpath(static_cast<size_t>(wlen));
            MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);
            DWORD dwAttrib = GetFileAttributesW(wpath.data());
            return (dwAttrib != INVALID_FILE_ATTRIBUTES && !(dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
#else
            struct stat st;
            if (stat(path.c_str(), &st) == 0) {
                return !S_ISDIR(st.st_mode);
            }
            return false;
#endif
        }

        inline bool DirectoryExists(const std::string& path) {
#if defined(_WIN32)
            int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
            if (wlen <= 0) return false;
            std::vector<wchar_t> wpath(static_cast<size_t>(wlen));
            MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);
            DWORD dwAttrib = GetFileAttributesW(wpath.data());
            return (dwAttrib != INVALID_FILE_ATTRIBUTES && (dwAttrib & FILE_ATTRIBUTE_DIRECTORY) != 0);
#else
            struct stat st;
            if (stat(path.c_str(), &st) == 0) {
                return S_ISDIR(st.st_mode);
            }
            return false;
#endif
        }

    } // namespace Detail

    // ========================================================================
    // 1. FilePickerCombo: Inline Toolbar File Dropdown
    // ========================================================================
    // Scans a directory and renders a compact dropdown selector.
    // Returns true when the user selects a new file.
    // ========================================================================
    inline bool FilePickerCombo(const char* label, std::string* current_file, const char* directory, const char* extensions = nullptr, ImGuiComboFlags flags = 0) {
        if (!current_file || !directory) return false;

        bool value_changed = false;
        std::string preview_text = current_file->empty() ? "(None)" : *current_file;
        // Show only filename in preview if a full path is stored
        size_t slash = preview_text.find_last_of("/\\");
        if (slash != std::string::npos) {
            preview_text = preview_text.substr(slash + 1);
        }

        if (ImGui::BeginCombo(label, preview_text.c_str(), flags)) {
            std::vector<FileDialogItem> items = Detail::ScanDirectory(directory, extensions ? extensions : "");
            
            if (items.empty()) {
                ImGui::TextDisabled("  (No matching files)");
            } else {
                for (const auto& item : items) {
                    if (item.is_directory) continue; // Only files in the combo selector

                    bool is_selected = (*current_file == item.name || *current_file == item.full_path);
                    if (ImGui::Selectable(item.name.c_str(), is_selected)) {
                        *current_file = item.name;
                        value_changed = true;
                    }
                    if (is_selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
            }
            ImGui::EndCombo();
        }
        return value_changed;
    }

    // C-string buffer overload for C-linkage and Lua bindings:
    inline bool FilePickerCombo(const char* label, char* file_buf, size_t file_buf_size, const char* directory, const char* extensions = nullptr, ImGuiComboFlags flags = 0) {
        if (!file_buf || file_buf_size == 0) return false;
        std::string current(file_buf);
        if (FilePickerCombo(label, &current, directory, extensions, flags)) {
            snprintf(file_buf, file_buf_size, "%s", current.c_str());
            return true;
        }
        return false;
    }

    // ========================================================================
    // 2. OpenFileDialog & SaveFileDialog: In-Cockpit Modal File Browser
    // ========================================================================
    // Renders an immediate-mode modal dialog inside the X-Plane viewport.
    // Returns true when the user confirms their selection ([Open] or [Save]).
    // ========================================================================
    namespace Detail {
        struct FileDialogState {
            std::string current_dir;
            std::string selected_file;
            char        filter_buf[64] = {0};
            char        filename_input[256] = {0};
            bool        needs_scan = true;
            std::vector<FileDialogItem> cached_items;
            std::vector<FileDialogEntryStyle> cached_styles;
            bool        was_open = false;
            std::string pending_target;
            std::string pending_full_path;
            bool        goto_path_open = false;
            bool        goto_path_focus = false;
            char        goto_path_input[1024] = {0};
            std::string goto_path_error;
            std::string filename_error;
            std::string root_dir;
            bool        restrict_to_root = false;
        };

        inline FileDialogState& GetDialogState(const char* title) {
            // Static registry keyed to dialog title
            static std::unordered_map<std::string, FileDialogState> s_DialogStates;
            return s_DialogStates[title ? title : "FileDialog"];
        }

        inline void ResetGotoPathState(FileDialogState& state) {
            state.goto_path_open = false;
            state.goto_path_focus = false;
            state.goto_path_input[0] = '\0';
            state.goto_path_error.clear();
        }

        inline void OpenGotoPathMode(FileDialogState& state) {
            state.goto_path_open = true;
            state.goto_path_focus = true;
            state.goto_path_error.clear();
            snprintf(state.goto_path_input, sizeof(state.goto_path_input), "%s", state.current_dir.c_str());
        }

        inline bool TryApplyGotoPath(FileDialogState& state,
                                     bool allow_new_file_in_existing_parent,
                                     const char* home_override = nullptr) {
            std::string resolved = ResolveGotoPathString(state.goto_path_input, state.current_dir, home_override);
            if (resolved.empty()) {
                state.goto_path_error = "Please enter a path.";
                return false;
            }
            if (state.restrict_to_root && !IsPathWithinRoot(resolved, state.root_dir)) {
                state.goto_path_error = "Access restricted to starting directory.";
                return false;
            }
            if (DirectoryExists(resolved)) {
                state.current_dir = resolved;
                state.needs_scan = true;
                state.selected_file.clear();
                state.filename_error.clear();
                state.goto_path_open = false;
                state.goto_path_focus = false;
                state.goto_path_error.clear();
                return true;
            }
            if (FileExists(resolved)) {
                std::string parent, fname;
                SplitParentAndName(resolved, parent, fname);
                if (state.restrict_to_root && !IsPathWithinRoot(parent, state.root_dir)) {
                    state.goto_path_error = "Access restricted to starting directory.";
                    return false;
                }
                state.current_dir = parent;
                state.needs_scan = true;
                state.selected_file = fname;
                state.filename_error.clear();
                snprintf(state.filename_input, sizeof(state.filename_input), "%s", fname.c_str());
                state.goto_path_open = false;
                state.goto_path_focus = false;
                state.goto_path_error.clear();
                return true;
            }
            if (allow_new_file_in_existing_parent) {
                std::string parent, fname;
                SplitParentAndName(resolved, parent, fname);
                if (state.restrict_to_root && !IsPathWithinRoot(parent, state.root_dir)) {
                    state.goto_path_error = "Access restricted to starting directory.";
                    return false;
                }
                if (!fname.empty() && DirectoryExists(parent)) {
                    state.current_dir = parent;
                    state.needs_scan = true;
                    state.selected_file.clear();
                    state.filename_error.clear();
                    snprintf(state.filename_input, sizeof(state.filename_input), "%s", fname.c_str());
                    state.goto_path_open = false;
                    state.goto_path_focus = false;
                    state.goto_path_error.clear();
                    return true;
                }
            }
            state.goto_path_error = "Path not found: " + resolved;
            return false;
        }

        inline void ResolveConfirmButton(const char* confirm_label,
                                         const char* fallback_label,
                                         const char* stable_id_suffix,
                                         std::string& out_btn_label,
                                         float& out_btn_width) {
            const char* raw = (confirm_label && confirm_label[0] != '\0') ? confirm_label : fallback_label;
            const char* id_pos = std::strstr(raw, "##");
            if (id_pos == raw) {
                raw = fallback_label;
                id_pos = nullptr;
            }
            const float txt_w = ImGui::CalcTextSize(raw, id_pos).x;
            out_btn_width = (std::max)(75.0f, txt_w + ImGui::GetStyle().FramePadding.x * 2.0f + 12.0f);
            if (id_pos != nullptr) {
                out_btn_label = raw;
            } else {
                out_btn_label = std::string(raw) + stable_id_suffix;
            }
        }

        inline void SetFileDialogHandCursor() {
#ifdef IMGEE_DYNAMIC_CURSORS_DEFINED
            ImGui::Detail::SetActiveMouseCursor(ImGuiMouseCursor_Hand);
#else
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
#endif
        }

        // Left-elides a display path to fit within max_width pixels, preferring path-separator
        // boundaries (".../FlyWithLua/Scripts") so the leaf folder remains visible, with a
        // UTF-8-safe character-boundary fallback if even the final segment exceeds max_width.
        inline std::string ElidePathLeft(const std::string& path, float max_width) {
            if (max_width <= 0.0f || path.empty()) return path;
            if (ImGui::CalcTextSize(path.c_str(), path.c_str() + path.size(), false).x <= max_width) {
                return path;
            }

            const std::string ellipsis = "...";
            const float ellipsis_w = ImGui::CalcTextSize(ellipsis.c_str(), ellipsis.c_str() + ellipsis.size(), false).x;
            if (ellipsis_w >= max_width) {
                return ellipsis;
            }

            for (size_t i = 0; i < path.size(); ++i) {
                if ((path[i] == '/' || path[i] == '\\') && (i + 1 < path.size())) {
                    std::string candidate = ellipsis + path.substr(i);
                    if (ImGui::CalcTextSize(candidate.c_str(), candidate.c_str() + candidate.size(), false).x <= max_width) {
                        return candidate;
                    }
                }
            }

            for (size_t i = 1; i < path.size(); ++i) {
                const unsigned char uc = static_cast<unsigned char>(path[i]);
                if ((uc & 0xC0u) == 0x80u) continue;
                std::string candidate = ellipsis + path.substr(i);
                if (ImGui::CalcTextSize(candidate.c_str(), candidate.c_str() + candidate.size(), false).x <= max_width) {
                    return candidate;
                }
            }

            return ellipsis;
        }

        inline void RenderNavigationAndPathBar(FileDialogState& state,
                                               const char* search_id,
                                               bool allow_new_file_in_existing_parent,
                                               bool allow_slash_shortcut) {
            const bool show_goto_this_frame = state.goto_path_open;

            const bool up_blocked = state.restrict_to_root &&
                (IsSameNormalizedPath(state.current_dir, state.root_dir) ||
                 !IsPathWithinRoot(GetParentDirectory(state.current_dir), state.root_dir));
            if (up_blocked) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
                ImGui::BeginDisabled(true);
#else
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
#endif
            }
            if (ImGui::Button("Up") && !up_blocked) {
                std::string parent = Detail::GetParentDirectory(state.current_dir);
                if (!state.restrict_to_root || Detail::IsPathWithinRoot(parent, state.root_dir)) {
                    state.current_dir = parent;
                    state.needs_scan = true;
                    state.filename_error.clear();
                    ResetGotoPathState(state);
                }
            }
            if (!up_blocked && ImGui::IsItemHovered()) {
                SetFileDialogHandCursor();
            }
            if (up_blocked) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
                ImGui::EndDisabled();
#else
                ImGui::PopStyleVar();
#endif
            }
            ImGui::SameLine();

            if (show_goto_this_frame) {
                ImGui::TextDisabled("Go to:");
                ImGui::SameLine();

                const ImGuiStyle& style = ImGui::GetStyle();
                const float go_w = (std::max)(36.0f, ImGui::CalcTextSize("Go").x + style.FramePadding.x * 2.0f + 8.0f);
                const float cancel_w = (std::max)(26.0f, ImGui::CalcTextSize("X").x + style.FramePadding.x * 2.0f + 4.0f);
                const float input_w = (std::max)(120.0f, ImGui::GetContentRegionAvail().x - go_w - cancel_w - style.ItemSpacing.x * 2.0f);

                ImGui::SetNextItemWidth(input_w);
                if (state.goto_path_focus) {
                    ImGui::SetKeyboardFocusHere();
                    state.goto_path_focus = false;
                }
                bool submit_goto = ImGui::InputTextWithHint(
                    "##goto_path_input",
                    "Go to path (~/Downloads, /path, G:/foo/bar)...",
                    state.goto_path_input,
                    sizeof(state.goto_path_input),
                    ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);

                ImGui::SameLine();
                if (ImGui::Button("Go##goto_path_go", ImVec2(go_w, 0.0f))) {
                    submit_goto = true;
                }
                if (ImGui::IsItemHovered()) {
                    SetFileDialogHandCursor();
                }
                ImGui::SameLine();
                if (ImGui::Button("X##goto_path_cancel", ImVec2(cancel_w, 0.0f))) {
                    ResetGotoPathState(state);
                    submit_goto = false;
                }
                if (ImGui::IsItemHovered()) {
                    SetFileDialogHandCursor();
                }

                if (submit_goto) {
                    TryApplyGotoPath(state, allow_new_file_in_existing_parent);
                }

                if (!state.goto_path_error.empty()) {
                    ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.35f, 1.0f), "%s", state.goto_path_error.c_str());
                }
                return;
            }

            // Clickable "Path:" label + current_dir display
            bool clicked_path = false;
            ImGui::TextDisabled("Path:");
            if (ImGui::IsItemHovered()) {
                SetFileDialogHandCursor();
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
                ImGui::TimedTooltip::Text("Click or press / to jump to a path");
#endif
            }
            if (ImGui::IsItemClicked(0)) {
                clicked_path = true;
            }
            ImGui::SameLine();

            const float win_w = ImGui::GetWindowWidth();
            const float search_box_w = 180.0f;
            const float search_reserve = search_box_w + ImGui::GetStyle().ItemSpacing.x * 2.0f;
            const float cursor_x = ImGui::GetCursorPosX();
            const float path_text_w = ImGui::CalcTextSize(
                state.current_dir.c_str(), state.current_dir.c_str() + state.current_dir.size(), false).x;

            // If window is wide enough and the path text doesn't collide, keep search on the same row.
            // Otherwise, wrap search to its own full-width row so path and search never collide.
            const bool can_fit_same_line = (win_w >= 520.0f) && ((cursor_x + path_text_w + search_reserve) < win_w);

            auto draw_clickable_path_value = [&](float max_path_w) {
                const std::string display_path = Detail::ElidePathLeft(state.current_dir, max_path_w);
                ImGui::TextUnformatted(display_path.c_str());
                if (ImGui::IsItemHovered()) {
                    SetFileDialogHandCursor();
                    const ImVec2 rmin = ImGui::GetItemRectMin();
                    const ImVec2 rmax = ImGui::GetItemRectMax();
                    ImGui::GetWindowDrawList()->AddLine(
                        ImVec2(rmin.x, rmax.y),
                        ImVec2(rmax.x, rmax.y),
                        ImGui::GetColorU32(ImGuiCol_TextDisabled),
                        1.0f);
#if defined(IMGUI_TOOLTIP_EXT_H) && !defined(IMGEE_DISABLE_TIMED_TOOLTIP) && !defined(CONTRIB_DISABLE_TIMED_TOOLTIP) && !defined(IMGUI_CONTRIB_DISABLE_TIMED_TOOLTIP)
                    ImGui::TimedTooltip::Text("%s\nClick or press / to jump to a path", state.current_dir.c_str());
#endif
                }
                if (ImGui::IsItemClicked(0)) {
                    clicked_path = true;
                }
            };

            if (can_fit_same_line) {
                const float max_path_w = (std::max)(24.0f, ImGui::GetContentRegionAvail().x - search_reserve);
                draw_clickable_path_value(max_path_w);
                ImGui::SameLine(win_w - search_box_w - ImGui::GetStyle().WindowPadding.x);
                ImGui::SetNextItemWidth(search_box_w);
                if (ImGui::InputTextWithHint(search_id, "Search...", state.filter_buf, sizeof(state.filter_buf))) {
                    // Filter string updated
                }
            } else {
                const float max_path_w = (std::max)(24.0f, ImGui::GetContentRegionAvail().x);
                draw_clickable_path_value(max_path_w);
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::InputTextWithHint(search_id, "Search...", state.filter_buf, sizeof(state.filter_buf))) {
                    // Filter string updated
                }
            }

            // Trigger Go-to-Path for the NEXT frame so any trigger '/' in InputQueueCharacters
            // is never consumed into goto_path_input.
            if (clicked_path || (allow_slash_shortcut && !ImGui::GetIO().WantTextInput && IsSlashShortcutPressed())) {
                OpenGotoPathMode(state);
            }
        }
    }

    inline bool OpenFileDialog(const char* title, bool* is_open, std::string* out_filepath, const FileDialogOptions& opts) {
        if (!is_open || !*is_open) {
            Detail::FileDialogState& state = Detail::GetDialogState(title);
            state.was_open = false;
            return false;
        }

        bool confirmed = false;
        Detail::FileDialogState& state = Detail::GetDialogState(title);

        if (!state.was_open) {
            std::string init_dir = Detail::NormalizePath((opts.starting_dir && opts.starting_dir[0] != '\0') ? opts.starting_dir : ".");
            if (opts.restrict_to_starting_dir) {
                if (!Detail::IsAbsolutePath(init_dir)) {
                    init_dir = Detail::ResolveGotoPathString(init_dir, Detail::GetCurrentWorkingDir());
                } else {
                    init_dir = Detail::NormalizeLexicalPath(init_dir);
                }
                state.root_dir = init_dir;
                state.restrict_to_root = true;
            } else {
                state.root_dir.clear();
                state.restrict_to_root = false;
            }
            state.current_dir = init_dir;
            state.needs_scan = true;
            state.selected_file.clear();
            state.filter_buf[0] = '\0';
            state.filename_input[0] = '\0';
            state.filename_error.clear();
            Detail::ResetGotoPathState(state);
            state.was_open = true;
        }

        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        const float margin = 16.0f;
        const float max_w = (disp.x > 100.0f) ? (std::max)(100.0f, disp.x - margin) : 560.0f;
        const float max_h = (disp.y > 100.0f) ? (std::max)(100.0f, disp.y - margin) : 380.0f;
        const float min_w = (std::min)(320.0f, max_w);
        const float min_h = (std::min)(220.0f, max_h);
        const float default_w = (std::max)(min_w, (std::min)(560.0f, max_w));
        const float default_h = (std::max)(min_h, (std::min)(380.0f, max_h));

        ImGui::SetNextWindowSize(ImVec2(default_w, default_h), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(min_w, min_h), ImVec2(max_w, max_h));
        if (disp.x > 100.0f && disp.y > 100.0f) {
            ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        }
        if (!ImGui::IsPopupOpen(title)) {
            ImGui::OpenPopup(title);
        }

        if (!ImGui::BeginPopupModal(title, is_open, ImGuiWindowFlags_NoScrollbar)) {
            state.was_open = false;
            return false;
        }

        // Escape exits Go-to-Path mode first without closing the file dialog
        if (Detail::IsEscapePressedCompat()) {
            if (state.goto_path_open) {
                Detail::ResetGotoPathState(state);
            } else {
                *is_open = false;
                state.was_open = false;
                ImGui::CloseCurrentPopup();
            }
        }

        // --- 1 & 2. Navigation, Clickable Path / Go-to-Path Bar & Live Search Filter ---
        Detail::RenderNavigationAndPathBar(state, "##search", false, true);

        ImGui::Separator();

        // Refresh directory cache & run optional entry classifier strictly once per scan
        if (state.needs_scan) {
            state.cached_items = Detail::ScanDirectory(state.current_dir, opts.extensions ? opts.extensions : "");
            state.cached_styles.assign(state.cached_items.size(), FileDialogEntryStyle());
            if (opts.classify_entry_fn != nullptr) {
                for (size_t i = 0; i < state.cached_items.size(); ++i) {
                    opts.classify_entry_fn(state.cached_items[i], state.cached_styles[i], opts.classify_user_data);
                }
            }
            state.needs_scan = false;
        }

        // --- 3. Directory & File List Table ---
        const float extra_h = (opts.extra_footer_fn != nullptr)
            ? ((opts.extra_footer_height > 0.0f) ? opts.extra_footer_height : ImGui::GetFrameHeightWithSpacing())
            : 0.0f;
        const float open_err_h = state.filename_error.empty() ? 0.0f : ImGui::GetTextLineHeightWithSpacing();
        const float footer_h = (std::max)(42.0f, ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f) + extra_h + open_err_h;
        float table_height = (std::max)(60.0f, ImGui::GetContentRegionAvail().y - footer_h);
        const std::string lower_filter = (state.filter_buf[0] != '\0') ? Detail::ToLowerAscii(state.filter_buf) : std::string();
        static const FileDialogEntryStyle kDefaultEntryStyle;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        if (ImGui::BeginChild("##file_list", ImVec2(0.0f, table_height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
#else
        if (ImGui::BeginChild("##file_list", ImVec2(0.0f, table_height), true, ImGuiWindowFlags_HorizontalScrollbar)) {
#endif
            const float child_start_x = ImGui::GetCursorPosX();
            const float child_right_x = child_start_x + ImGui::GetContentRegionAvail().x;
            const float row_min_gap   = ImGui::GetStyle().ItemSpacing.x * 2.0f;
            const float row_right_pad = ImGui::GetStyle().ItemSpacing.x;

            auto draw_right_note = [&](const std::string& row_lbl, const std::string& note) {
                if (note.empty()) return;
                const float lbl_w  = ImGui::CalcTextSize(row_lbl.c_str(), nullptr, true).x;
                const float note_w = ImGui::CalcTextSize(note.c_str(), note.c_str() + note.size(), false).x;
                const float rx     = (std::max)(child_start_x + lbl_w + row_min_gap,
                                                child_right_x - note_w - row_right_pad);
                ImGui::SameLine(rx);
                ImGui::TextDisabled("%s", note.c_str());
            };

            for (size_t idx = 0; idx < state.cached_items.size(); ++idx) {
                const FileDialogItem& item = state.cached_items[idx];
                const FileDialogEntryStyle& estyle = (idx < state.cached_styles.size())
                    ? state.cached_styles[idx]
                    : kDefaultEntryStyle;

                // Locale-safe ASCII case-insensitive filter match
                if (!lower_filter.empty()) {
                    if (Detail::ToLowerAscii(item.name).find(lower_filter) == std::string::npos) {
                        continue;
                    }
                }

                std::string row_label;
                if (!estyle.tag_label.empty()) {
                    row_label = estyle.tag_label + "  " + item.name;
                } else if (item.is_directory && estyle.is_bundle) {
                    row_label = "[PKG]  " + item.name;
                } else if (item.is_directory) {
                    row_label = "[DIR]  " + item.name;
                } else {
                    row_label = "       " + item.name;
                }

                std::string right_note;
                if (!estyle.status_note.empty()) {
                    right_note = estyle.status_note;
                } else if (!item.is_directory) {
                    right_note = Detail::FormatFileSize(item.size_bytes);
                }

                if (estyle.disabled) {
                    // Dimmed, non-selectable & non-confirmable entry (still shows status_note)
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18500)
                    ImGui::BeginDisabled(true);
                    (void)ImGui::Selectable(row_label.c_str(), false, ImGuiSelectableFlags_Disabled);
                    draw_right_note(row_label, right_note);
                    ImGui::EndDisabled();
#else
                    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.55f);
                    (void)ImGui::Selectable(row_label.c_str(), false, ImGuiSelectableFlags_Disabled);
                    draw_right_note(row_label, right_note);
                    ImGui::PopStyleVar();
#endif
                } else if (item.is_directory && !estyle.is_bundle) {
                    // Ordinary directory entry: click descends
                    if (ImGui::Selectable(row_label.c_str(), false)) {
                        state.current_dir = item.full_path;
                        state.needs_scan = true;
                        state.selected_file.clear();
                        state.filename_error.clear();
                        Detail::ResetGotoPathState(state);
                    }
                    if (ImGui::IsItemHovered()) {
                        Detail::SetFileDialogHandCursor();
                    }
                    draw_right_note(row_label, right_note);
                } else {
                    // Selectable file OR atomic bundle directory (click selects, double-click confirms; never descends)
                    const bool is_sel = (state.selected_file == item.name);
                    if (ImGui::Selectable(row_label.c_str(), is_sel)) {
                        state.selected_file = item.name;
                        state.filename_error.clear();
                        snprintf(state.filename_input, sizeof(state.filename_input), "%s", item.name.c_str());
                    }
                    if (ImGui::IsItemHovered()) {
                        Detail::SetFileDialogHandCursor();
                        if (ImGui::IsMouseDoubleClicked(0)) {
                            state.selected_file = item.name;
                            state.filename_error.clear();
                            if (out_filepath) *out_filepath = item.full_path;
                            if (opts.out_action_index) *opts.out_action_index = 0;
                            confirmed = true;
                            *is_open = false;
                            state.was_open = false;
                            ImGui::CloseCurrentPopup();
                        }
                    }
                    draw_right_note(row_label, right_note);
                }
            }
        }
        ImGui::EndChild();

        ImGui::Separator();

        // Optional custom footer hook (drawn between file list separator and File: action bar)
        if (opts.extra_footer_fn != nullptr) {
            std::string sel_full_path;
            bool sel_is_bundle = false;
            std::string probe_name = state.filename_input[0] ? std::string(state.filename_input) : state.selected_file;
            if (!probe_name.empty()) {
                for (size_t i = 0; i < state.cached_items.size(); ++i) {
                    if (state.cached_items[i].name == probe_name) {
                        const bool is_dis = (i < state.cached_styles.size()) && state.cached_styles[i].disabled;
                        if (!is_dis) {
                            sel_full_path = state.cached_items[i].full_path;
                            sel_is_bundle = state.cached_items[i].is_directory &&
                                            (i < state.cached_styles.size()) && state.cached_styles[i].is_bundle;
                        }
                        break;
                    }
                }
            }
            opts.extra_footer_fn(state.current_dir.c_str(),
                                 sel_full_path.c_str(),
                                 sel_is_bundle,
                                 opts.extra_footer_user_data);
        }

        // --- 4. Bottom Action Bar ---
        auto try_open = [&](int action_idx) {
            std::string clean_name;
            std::string val_err;
            if (!Detail::ValidateDialogFilename(state.filename_input, clean_name, val_err)) {
                state.filename_error = val_err;
                return;
            }
            const FileDialogItem*       matched_item  = nullptr;
            const FileDialogEntryStyle* matched_style = nullptr;
            for (size_t i = 0; i < state.cached_items.size(); ++i) {
                if (state.cached_items[i].name == clean_name) {
                    matched_item  = &state.cached_items[i];
                    matched_style = (i < state.cached_styles.size()) ? &state.cached_styles[i] : nullptr;
                    break;
                }
            }
            if (matched_style && matched_style->disabled) {
                state.filename_error = matched_style->status_note.empty()
                    ? "Selected item is unavailable."
                    : ("Unavailable: " + matched_style->status_note);
                return;
            }
            std::string chosen = matched_item ? matched_item->full_path : Detail::JoinPath(state.current_dir, clean_name);
            const bool is_allowed_bundle = (matched_item != nullptr &&
                                            matched_item->is_directory &&
                                            matched_style != nullptr &&
                                            matched_style->is_bundle &&
                                            !matched_style->disabled &&
                                            Detail::DirectoryExists(chosen));
            if (!is_allowed_bundle && !Detail::FileExists(chosen)) {
                state.filename_error = Detail::DirectoryExists(chosen)
                    ? "Selected path is a directory, not a file."
                    : ("File not found: " + clean_name);
                return;
            }
            state.filename_error.clear();
            if (out_filepath) *out_filepath = chosen;
            if (opts.out_action_index) *opts.out_action_index = action_idx;
            confirmed = true;
            *is_open = false;
            state.was_open = false;
            ImGui::CloseCurrentPopup();
        };

        const bool has_secondary = (opts.secondary_confirm_label != nullptr && opts.secondary_confirm_label[0] != '\0');
        std::string confirm_btn_text;
        float confirm_btn_w = 75.0f;
        Detail::ResolveConfirmButton(opts.confirm_label, "Open", "##imgee_fd_open", confirm_btn_text, confirm_btn_w);

        std::string secondary_btn_text;
        float secondary_btn_w = 0.0f;
        if (has_secondary) {
            Detail::ResolveConfirmButton(opts.secondary_confirm_label, "Action", "##imgee_fd_open2", secondary_btn_text, secondary_btn_w);
        }

        const float cancel_btn_w = 75.0f;
        const float item_sp = ImGui::GetStyle().ItemSpacing.x;
        const float action_reserve_w = confirm_btn_w +
            (has_secondary ? (secondary_btn_w + item_sp) : 0.0f) +
            cancel_btn_w + item_sp * 2.0f + 4.0f;

        ImGui::TextUnformatted("File:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth((std::max)(60.0f, ImGui::GetContentRegionAvail().x - action_reserve_w));
        const bool open_enter = ImGui::InputText("##sel_file", state.filename_input, sizeof(state.filename_input), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsItemEdited()) {
            state.filename_error.clear();
        }
        if (open_enter) {
            try_open(0);
        }

        ImGui::SameLine();
        if (ImGui::Button(confirm_btn_text.c_str(), ImVec2(confirm_btn_w, 0.0f))) {
            try_open(0);
        }
        if (ImGui::IsItemHovered()) {
            Detail::SetFileDialogHandCursor();
        }
        if (has_secondary) {
            ImGui::SameLine();
            if (ImGui::Button(secondary_btn_text.c_str(), ImVec2(secondary_btn_w, 0.0f))) {
                try_open(1);
            }
            if (ImGui::IsItemHovered()) {
                Detail::SetFileDialogHandCursor();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(cancel_btn_w, 0.0f))) {
            *is_open = false;
            state.was_open = false;
            ImGui::CloseCurrentPopup();
        }
        if (ImGui::IsItemHovered()) {
            Detail::SetFileDialogHandCursor();
        }

        if (!state.filename_error.empty()) {
            ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.35f, 1.0f), "%s", state.filename_error.c_str());
        }

        ImGui::EndPopup();
        return confirmed;
    }

    inline bool OpenFileDialog(const char* title, bool* is_open, std::string* out_filepath, const char* starting_dir = ".", const char* extensions = nullptr, const char* confirm_label = "Open", bool restrict_to_starting_dir = false) {
        FileDialogOptions opts;
        opts.starting_dir             = starting_dir;
        opts.extensions               = extensions;
        opts.confirm_label            = confirm_label;
        opts.restrict_to_starting_dir = restrict_to_starting_dir;
        return OpenFileDialog(title, is_open, out_filepath, opts);
    }

    inline bool SaveFileDialog(const char* title, bool* is_open, std::string* out_filepath, const char* starting_dir = ".", const char* default_filename = "", const char* extensions = nullptr, const char* confirm_label = "Save", bool restrict_to_starting_dir = false) {
        if (!is_open || !*is_open) {
            Detail::FileDialogState& state = Detail::GetDialogState(title);
            state.was_open = false;
            return false;
        }

        bool confirmed = false;
        Detail::FileDialogState& state = Detail::GetDialogState(title);

        if (!state.was_open) {
            std::string init_dir = Detail::NormalizePath((starting_dir && starting_dir[0] != '\0') ? starting_dir : ".");
            if (restrict_to_starting_dir) {
                if (!Detail::IsAbsolutePath(init_dir)) {
                    init_dir = Detail::ResolveGotoPathString(init_dir, Detail::GetCurrentWorkingDir());
                } else {
                    init_dir = Detail::NormalizeLexicalPath(init_dir);
                }
                state.root_dir = init_dir;
                state.restrict_to_root = true;
            } else {
                state.root_dir.clear();
                state.restrict_to_root = false;
            }
            state.current_dir = init_dir;
            if (default_filename && default_filename[0] != '\0') {
                snprintf(state.filename_input, sizeof(state.filename_input), "%s", default_filename);
                state.selected_file = default_filename;
            } else {
                state.filename_input[0] = '\0';
                state.selected_file.clear();
            }
            state.filter_buf[0] = '\0';
            state.filename_error.clear();
            state.pending_target.clear();
            state.pending_full_path.clear();
            Detail::ResetGotoPathState(state);
            state.needs_scan = true;
            state.was_open = true;
        }

        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        const float margin = 16.0f;
        const float max_w = (disp.x > 100.0f) ? (std::max)(100.0f, disp.x - margin) : 560.0f;
        const float max_h = (disp.y > 100.0f) ? (std::max)(100.0f, disp.y - margin) : 380.0f;
        const float min_w = (std::min)(320.0f, max_w);
        const float min_h = (std::min)(220.0f, max_h);
        const float default_w = (std::max)(min_w, (std::min)(560.0f, max_w));
        const float default_h = (std::max)(min_h, (std::min)(380.0f, max_h));

        ImGui::SetNextWindowSize(ImVec2(default_w, default_h), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(min_w, min_h), ImVec2(max_w, max_h));
        if (disp.x > 100.0f && disp.y > 100.0f) {
            ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        }
        if (!ImGui::IsPopupOpen(title)) {
            ImGui::OpenPopup(title);
        }

        if (!ImGui::BeginPopupModal(title, is_open, ImGuiWindowFlags_NoScrollbar)) {
            state.was_open = false;
            return false;
        }

        std::string overwrite_popup_title = std::string("Confirm Overwrite##") + (title ? title : "SaveAs");
        const bool overwrite_open = ImGui::IsPopupOpen(overwrite_popup_title.c_str());

        // Escape exits Go-to-Path mode first without closing the file dialog
        if (!overwrite_open && Detail::IsEscapePressedCompat()) {
            if (state.goto_path_open) {
                Detail::ResetGotoPathState(state);
            } else {
                *is_open = false;
                state.was_open = false;
                ImGui::CloseCurrentPopup();
            }
        }

        // Helper to attempt save (with strict filename validation & overwrite check)
        auto try_save = [&]() {
            std::string target;
            std::string val_err;
            if (!Detail::ValidateDialogFilename(state.filename_input, target, val_err)) {
                state.filename_error = val_err;
                return;
            }
            // Auto-append primary extension if missing and an extension filter is provided
            if (extensions && extensions[0] != '\0' && target.find('.') == std::string::npos) {
                std::string first_ext = extensions;
                size_t sep = first_ext.find_first_of(";, ");
                if (sep != std::string::npos) first_ext = first_ext.substr(0, sep);
                while (!first_ext.empty() && first_ext.front() == '*') first_ext.erase(0, 1);
                if (!first_ext.empty() && first_ext != "." && first_ext != ".*") {
                    if (first_ext.front() != '.') first_ext = "." + first_ext;
                    target += first_ext;
                }
            }
            std::string full_path = Detail::JoinPath(state.current_dir, target);
            if (Detail::DirectoryExists(full_path)) {
                state.filename_error = "Cannot overwrite a directory: " + target;
                return;
            }
            state.filename_error.clear();
            if (Detail::FileExists(full_path)) {
                state.pending_target = target;
                state.pending_full_path = full_path;
                ImGui::OpenPopup(overwrite_popup_title.c_str());
            } else {
                if (out_filepath) *out_filepath = full_path;
                confirmed = true;
                *is_open = false;
                state.was_open = false;
                ImGui::CloseCurrentPopup();
            }
        };

        // --- 1 & 2. Navigation, Clickable Path / Go-to-Path Bar & Live Search Filter ---
        Detail::RenderNavigationAndPathBar(state, "##save_search", true, !overwrite_open);

        ImGui::Separator();

        if (state.needs_scan) {
            state.cached_items = Detail::ScanDirectory(state.current_dir, extensions ? extensions : "");
            state.cached_styles.clear();
            state.needs_scan = false;
        }

        // --- 3. Directory & File List Table ---
        const float save_err_h = state.filename_error.empty() ? 0.0f : ImGui::GetTextLineHeightWithSpacing();
        const float footer_h = (std::max)(42.0f, ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f) + save_err_h;
        float table_height = (std::max)(60.0f, ImGui::GetContentRegionAvail().y - footer_h);
        const std::string lower_save_filter = (state.filter_buf[0] != '\0') ? Detail::ToLowerAscii(state.filter_buf) : std::string();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
        if (ImGui::BeginChild("##save_file_list", ImVec2(0.0f, table_height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
#else
        if (ImGui::BeginChild("##save_file_list", ImVec2(0.0f, table_height), true, ImGuiWindowFlags_HorizontalScrollbar)) {
#endif
            const float child_start_x = ImGui::GetCursorPosX();
            const float child_right_x = child_start_x + ImGui::GetContentRegionAvail().x;
            const float row_min_gap   = ImGui::GetStyle().ItemSpacing.x * 2.0f;
            const float row_right_pad = ImGui::GetStyle().ItemSpacing.x;

            for (const auto& item : state.cached_items) {
                // Locale-safe ASCII case-insensitive filter match
                if (!lower_save_filter.empty()) {
                    if (Detail::ToLowerAscii(item.name).find(lower_save_filter) == std::string::npos) continue;
                }

                if (item.is_directory) {
                    std::string dir_label = "[DIR]  " + item.name;
                    if (ImGui::Selectable(dir_label.c_str(), false)) {
                        state.current_dir = item.full_path;
                        state.needs_scan = true;
                        state.filename_error.clear();
                        Detail::ResetGotoPathState(state);
                    }
                    if (ImGui::IsItemHovered()) {
                        Detail::SetFileDialogHandCursor();
                    }
                } else {
                    bool is_sel = (state.selected_file == item.name);
                    std::string file_label = "       " + item.name;
                    if (ImGui::Selectable(file_label.c_str(), is_sel)) {
                        state.selected_file = item.name;
                        state.filename_error.clear();
                        snprintf(state.filename_input, sizeof(state.filename_input), "%s", item.name.c_str());
                    }
                    if (ImGui::IsItemHovered()) {
                        Detail::SetFileDialogHandCursor();
                        if (ImGui::IsMouseDoubleClicked(0)) {
                            state.selected_file = item.name;
                            state.filename_error.clear();
                            snprintf(state.filename_input, sizeof(state.filename_input), "%s", item.name.c_str());
                            try_save();
                        }
                    }
                    const std::string sz_str = Detail::FormatFileSize(item.size_bytes);
                    const float lbl_w = ImGui::CalcTextSize(file_label.c_str(), nullptr, true).x;
                    const float sz_w  = ImGui::CalcTextSize(sz_str.c_str(), sz_str.c_str() + sz_str.size(), false).x;
                    const float rx    = (std::max)(child_start_x + lbl_w + row_min_gap,
                                                   child_right_x - sz_w - row_right_pad);
                    ImGui::SameLine(rx);
                    ImGui::TextDisabled("%s", sz_str.c_str());
                }
            }
        }
        ImGui::EndChild();

        ImGui::Separator();

        // --- 4. Bottom Action Bar ---
        std::string confirm_btn_text;
        float confirm_btn_w = 75.0f;
        Detail::ResolveConfirmButton(confirm_label, "Save", "##imgee_fd_save", confirm_btn_text, confirm_btn_w);
        const float cancel_btn_w = 75.0f;
        const float action_reserve_w = confirm_btn_w + cancel_btn_w + ImGui::GetStyle().ItemSpacing.x * 2.0f + 4.0f;

        ImGui::TextUnformatted("Save As:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth((std::max)(60.0f, ImGui::GetContentRegionAvail().x - action_reserve_w));
        const bool save_enter = ImGui::InputText("##save_filename", state.filename_input, sizeof(state.filename_input), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::IsItemEdited()) {
            state.filename_error.clear();
        }
        if (save_enter) {
            try_save();
        }

        ImGui::SameLine();
        if (ImGui::Button(confirm_btn_text.c_str(), ImVec2(confirm_btn_w, 0.0f))) {
            try_save();
        }
        if (ImGui::IsItemHovered()) {
            Detail::SetFileDialogHandCursor();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(cancel_btn_w, 0.0f))) {
            *is_open = false;
            state.was_open = false;
            ImGui::CloseCurrentPopup();
        }
        if (ImGui::IsItemHovered()) {
            Detail::SetFileDialogHandCursor();
        }

        if (!state.filename_error.empty()) {
            ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.35f, 1.0f), "%s", state.filename_error.c_str());
        }

        // --- 5. Overwrite Confirmation Modal ---
        bool close_parent = false;
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM < 18000
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
#else
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
#endif
        if (ImGui::BeginPopupModal(overwrite_popup_title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Spacing();
            ImGui::Text("A file named \"%s\" already exists.", state.pending_target.c_str());
            ImGui::TextUnformatted("Do you want to replace it?");
            ImGui::Spacing();
            ImGui::TextDisabled("Replacing it will overwrite its current contents.");
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::Button("Overwrite", ImVec2(90.0f, 0.0f))) {
                if (out_filepath) *out_filepath = state.pending_full_path;
                confirmed = true;
                *is_open = false;
                state.was_open = false;
                ImGui::CloseCurrentPopup(); // Closes Confirm Overwrite modal
                close_parent = true;
            }
            if (ImGui::IsItemHovered()) {
                Detail::SetFileDialogHandCursor();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(90.0f, 0.0f)) || Detail::IsEscapePressedCompat()) {
                ImGui::CloseCurrentPopup(); // Closes Confirm Overwrite modal only
            }
            if (ImGui::IsItemHovered()) {
                Detail::SetFileDialogHandCursor();
            }
            ImGui::SetItemDefaultFocus();
            ImGui::EndPopup();
        }

        if (close_parent) {
            ImGui::CloseCurrentPopup(); // Closes SaveFileDialog modal
        }

        ImGui::EndPopup();
        return confirmed;
    }

    // C-string buffer overloads for Lua / C-linkage
    inline bool OpenFileDialog(const char* title, bool* is_open, char* out_buf, size_t out_buf_size, const char* starting_dir = ".", const char* extensions = nullptr, const char* confirm_label = "Open", bool restrict_to_starting_dir = false) {
        if (!out_buf || out_buf_size == 0) return false;
        std::string chosen;
        if (OpenFileDialog(title, is_open, &chosen, starting_dir, extensions, confirm_label, restrict_to_starting_dir)) {
            snprintf(out_buf, out_buf_size, "%s", chosen.c_str());
            return true;
        }
        return false;
    }

    inline bool SaveFileDialog(const char* title, bool* is_open, char* out_buf, size_t out_buf_size, const char* starting_dir = ".", const char* default_filename = "", const char* extensions = nullptr, const char* confirm_label = "Save", bool restrict_to_starting_dir = false) {
        if (!out_buf || out_buf_size == 0) return false;
        std::string chosen;
        if (SaveFileDialog(title, is_open, &chosen, starting_dir, default_filename, extensions, confirm_label, restrict_to_starting_dir)) {
            snprintf(out_buf, out_buf_size, "%s", chosen.c_str());
            return true;
        }
        return false;
    }

} // namespace ImGui

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#pragma pop_macro("max")
#pragma pop_macro("min")
#endif

#endif // IMGUI_FILE_DIALOG_H
#endif // !CONTRIB_DISABLE_FILE_DIALOG
