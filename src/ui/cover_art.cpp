#include "ui/cover_art.hpp"

#include "app/app.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define NOGDI
#define NOUSER
#include <windows.h>
#include <winhttp.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace gdox::ui::cover {
namespace {

constexpr int max_cover_dimension = 512;
constexpr std::size_t max_download_bytes = 4U * 1024U * 1024U;
constexpr std::time_t miss_ttl_seconds = 7 * 24 * 60 * 60;

struct fetch_job {
    std::string key;
    gdox_media_platform platform;
    std::string id;
};

struct entry {
    enum class status { pending, decoded, ready, missing };
    status state = status::pending;
    Image image{};
    Texture2D texture{};
};

std::mutex state_mutex;
std::condition_variable queue_cv;
std::unordered_map<std::string, entry> entries;
std::queue<fetch_job> job_queue;
std::thread worker;
bool worker_running = false;
bool stopping = false;

std::string cache_key(gdox_media_platform platform, const char *id)
{
    const char *prefix = nullptr;
    switch (platform) {
        case GDOX_MEDIA_PLATFORM_XBOX:
            prefix = "xbox-";
            break;
        case GDOX_MEDIA_PLATFORM_XBOX_360:
            prefix = "x360-";
            break;
        case GDOX_MEDIA_PLATFORM_GAMECUBE:
        case GDOX_MEDIA_PLATFORM_WII:
            prefix = "nintendo-";
            break;
        case GDOX_MEDIA_PLATFORM_NONE:
            return {};
    }
    if (prefix == nullptr || id == nullptr || id[0] == '\0') {
        return {};
    }
    std::string key(prefix);
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(id);
         *p != '\0';
         ++p) {
        if (!std::isalnum(*p)) {
            return {};
        }
        key.push_back(static_cast<char>(std::toupper(*p)));
    }
    return key;
}

std::string cache_file_path(const std::string &key, const char *suffix)
{
    char directory[GDOX_EMULATOR_PATH_CAPACITY];

    if (!gdox_app_cover_cache_directory(directory, sizeof(directory))) {
        return {};
    }
#if defined(_WIN32)
    return std::string(directory) + "\\" + key + suffix;
#else
    return std::string(directory) + "/" + key + suffix;
#endif
}

bool is_supported_image_header(const unsigned char *bytes, std::size_t size)
{
    if (size < 8U) {
        return false;
    }
    const bool is_png = bytes[0] == 0x89U && bytes[1] == 0x50U
        && bytes[2] == 0x4EU && bytes[3] == 0x47U;
    const bool is_jpg = bytes[0] == 0xFFU && bytes[1] == 0xD8U
        && bytes[2] == 0xFFU;
    return is_png || is_jpg;
}

bool file_is_image(const std::string &path)
{
    unsigned char header[8] = {};
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    const std::size_t read = std::fread(header, 1U, sizeof(header), file);
    (void)std::fclose(file);
    return is_supported_image_header(header, read);
}

bool recent_miss_exists(const std::string &key)
{
    const std::string miss_path = cache_file_path(key, ".miss");
    if (miss_path.empty()) {
        return false;
    }
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExA(miss_path.c_str(), GetFileExInfoStandard, &data)) {
        return false;
    }
    FILETIME now_ft{};
    GetSystemTimeAsFileTime(&now_ft);
    ULARGE_INTEGER now_u{}, file_u{};
    now_u.LowPart = now_ft.dwLowDateTime;
    now_u.HighPart = now_ft.dwHighDateTime;
    file_u.LowPart = data.ftLastWriteTime.dwLowDateTime;
    file_u.HighPart = data.ftLastWriteTime.dwHighDateTime;
    if (now_u.QuadPart < file_u.QuadPart) {
        return false;
    }
    const ULONGLONG age_seconds =
        (now_u.QuadPart - file_u.QuadPart) / 10000000ULL;
    return age_seconds < static_cast<ULONGLONG>(miss_ttl_seconds);
#else
    struct stat st{};
    if (stat(miss_path.c_str(), &st) != 0) {
        return false;
    }
    const std::time_t now = std::time(nullptr);
    return now >= st.st_mtime && (now - st.st_mtime) < miss_ttl_seconds;
#endif
}

void write_miss_marker(const std::string &key)
{
    const std::string miss_path = cache_file_path(key, ".miss");
    if (miss_path.empty()) {
        return;
    }
    FILE *file = std::fopen(miss_path.c_str(), "wb");
    if (file != nullptr) {
        (void)std::fclose(file);
    }
}

std::vector<std::string> candidate_urls(
    gdox_media_platform platform,
    const std::string &id
)
{
    if (platform == GDOX_MEDIA_PLATFORM_XBOX) {
        if (id.size() != 8U) {
            return {};
        }
        char *end = nullptr;
        const unsigned long raw = std::strtoul(id.c_str(), &end, 16);
        if (end == nullptr || *end != '\0') {
            return {};
        }
        const unsigned char hi = static_cast<unsigned char>((raw >> 24U) & 0xFFU);
        const unsigned char lo = static_cast<unsigned char>((raw >> 16U) & 0xFFU);
        if (!std::isalnum(hi) || !std::isalnum(lo)) {
            return {};
        }
        char slug[16];
        (void)std::snprintf(
            slug, sizeof(slug), "%c%c/%03lu",
            static_cast<char>(hi), static_cast<char>(lo), raw & 0xFFFFUL
        );
        return {
            std::string("https://raw.githubusercontent.com/xemu-project/xdb/main/titles/")
                + slug + "/cover_front.jpg",
        };
    }
    if (platform == GDOX_MEDIA_PLATFORM_XBOX_360) {
        if (id.size() != 8U) {
            return {};
        }
        std::string lower = id;
        for (char &c : lower) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return {
            "https://download-ssl.xbox.com/content/images/66acd000-77fe-1000-9115-d802"
                + lower + "/1033/boxartlg.jpg",
        };
    }
    if (platform == GDOX_MEDIA_PLATFORM_GAMECUBE
        || platform == GDOX_MEDIA_PLATFORM_WII) {
        if (id.size() != 6U) {
            return {};
        }
        const char *region = "US";
        switch (std::toupper(static_cast<unsigned char>(id[3]))) {
            case 'J':
                region = "JA";
                break;
            case 'P':
            case 'D':
            case 'F':
            case 'I':
            case 'S':
            case 'X':
            case 'Y':
                region = "EN";
                break;
            default:
                region = "US";
                break;
        }
        return {
            std::string("https://art.gametdb.com/wii/cover/") + region + "/" + id + ".png",
            std::string("https://art.gametdb.com/wii/cover/US/") + id + ".png",
            std::string("https://art.gametdb.com/wii/cover/EN/") + id + ".png",
        };
    }
    return {};
}

#if defined(_WIN32)
bool download_url(const std::string &url, const std::string &destination)
{
    int wide_len = MultiByteToWideChar(
        CP_UTF8, 0, url.c_str(), -1, nullptr, 0
    );
    if (wide_len <= 0) {
        return false;
    }
    std::wstring wide_url(static_cast<std::size_t>(wide_len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url.c_str(), -1, wide_url.data(), wide_len);

    URL_COMPONENTSW components{};
    wchar_t host[256] = {};
    wchar_t path[1024] = {};
    components.dwStructSize = sizeof(components);
    components.lpszHostName = host;
    components.dwHostNameLength = static_cast<DWORD>(std::size(host));
    components.lpszUrlPath = path;
    components.dwUrlPathLength = static_cast<DWORD>(std::size(path));
    if (!WinHttpCrackUrl(wide_url.c_str(), 0, 0, &components)
        || components.nScheme != INTERNET_SCHEME_HTTPS) {
        return false;
    }

    HINTERNET session = WinHttpOpen(
        L"GDOX",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (session == nullptr) {
        return false;
    }
    WinHttpSetTimeouts(session, 8000, 8000, 8000, 10000);
    HINTERNET connection = WinHttpConnect(session, host, components.nPort, 0);
    HINTERNET request = connection == nullptr ? nullptr : WinHttpOpenRequest(
        connection, L"GET", path, nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE
    );
    bool ok = false;
    if (request != nullptr
        && WinHttpSendRequest(
            request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0
        )
        && WinHttpReceiveResponse(request, nullptr)) {
        DWORD status_code = 0;
        DWORD status_size = sizeof(status_code);
        if (WinHttpQueryHeaders(
                request,
                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX,
                &status_code,
                &status_size,
                WINHTTP_NO_HEADER_INDEX
            ) && status_code == 200U) {
            int dst_len = MultiByteToWideChar(
                CP_UTF8, 0, destination.c_str(), -1, nullptr, 0
            );
            std::wstring wide_dst(
                static_cast<std::size_t>(std::max(dst_len, 1)), L'\0'
            );
            if (dst_len > 0) {
                MultiByteToWideChar(
                    CP_UTF8, 0, destination.c_str(), -1, wide_dst.data(), dst_len
                );
            }
            HANDLE file = dst_len <= 0 ? INVALID_HANDLE_VALUE : CreateFileW(
                wide_dst.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL, nullptr
            );
            if (file != INVALID_HANDLE_VALUE) {
                std::size_t total = 0U;
                unsigned char buffer[16384];
                bool write_ok = true;
                for (;;) {
                    DWORD available = 0;
                    if (!WinHttpQueryDataAvailable(request, &available)) {
                        write_ok = false;
                        break;
                    }
                    if (available == 0U) {
                        break;
                    }
                    DWORD chunk = std::min<DWORD>(
                        available, static_cast<DWORD>(sizeof(buffer))
                    );
                    DWORD read = 0;
                    if (!WinHttpReadData(request, buffer, chunk, &read)) {
                        write_ok = false;
                        break;
                    }
                    if (read == 0U) {
                        break;
                    }
                    if (total + read > max_download_bytes) {
                        write_ok = false;
                        break;
                    }
                    DWORD written = 0;
                    if (!WriteFile(file, buffer, read, &written, nullptr)
                        || written != read) {
                        write_ok = false;
                        break;
                    }
                    total += read;
                }
                CloseHandle(file);
                ok = write_ok && total >= 8U;
                if (!ok) {
                    DeleteFileW(wide_dst.c_str());
                }
            }
        }
    }
    if (request != nullptr) {
        WinHttpCloseHandle(request);
    }
    if (connection != nullptr) {
        WinHttpCloseHandle(connection);
    }
    WinHttpCloseHandle(session);
    return ok;
}
#else
bool download_url(const std::string &url, const std::string &destination)
{
    char max_size[32];
    (void)std::snprintf(
        max_size, sizeof(max_size), "%zu", max_download_bytes
    );
    char *argv[] = {
        const_cast<char *>("curl"),
        const_cast<char *>("-fsSL"),
        const_cast<char *>("--max-time"),
        const_cast<char *>("12"),
        const_cast<char *>("--max-filesize"),
        max_size,
        const_cast<char *>("-o"),
        const_cast<char *>(destination.c_str()),
        const_cast<char *>(url.c_str()),
        nullptr,
    };
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid = 0;
    const int spawn_status = posix_spawnp(
        &pid, "curl", &actions, nullptr, argv, environ
    );
    posix_spawn_file_actions_destroy(&actions);
    if (spawn_status != 0) {
        return false;
    }
    int status = 0;
    for (;;) {
        const pid_t result = waitpid(pid, &status, WNOHANG);
        if (result == pid) {
            return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        }
        if (result < 0) {
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            if (stopping) {
                (void)kill(pid, SIGTERM);
                (void)waitpid(pid, &status, 0);
                (void)std::remove(destination.c_str());
                return false;
            }
        }
        struct timespec delay{0, 25000000L};
        (void)nanosleep(&delay, nullptr);
    }
}
#endif

const char *detect_image_extension(const unsigned char *bytes, std::size_t size)
{
    if (size < 8U) {
        return nullptr;
    }
    if (bytes[0] == 0x89U && bytes[1] == 0x50U
        && bytes[2] == 0x4EU && bytes[3] == 0x47U) {
        return ".png";
    }
    if (bytes[0] == 0xFFU && bytes[1] == 0xD8U && bytes[2] == 0xFFU) {
        return ".jpg";
    }
    return nullptr;
}

Image load_and_resize(const std::string &path)
{
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return {};
    }
    if (std::fseek(file, 0, SEEK_END) != 0) {
        (void)std::fclose(file);
        return {};
    }
    const long size = std::ftell(file);
    if (size <= 8L || static_cast<std::size_t>(size) > max_download_bytes
        || std::fseek(file, 0, SEEK_SET) != 0) {
        (void)std::fclose(file);
        return {};
    }
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    const std::size_t read = std::fread(bytes.data(), 1U, bytes.size(), file);
    (void)std::fclose(file);
    if (read != bytes.size()) {
        return {};
    }
    const char *extension = detect_image_extension(bytes.data(), bytes.size());
    if (extension == nullptr) {
        return {};
    }
    Image image = LoadImageFromMemory(
        extension, bytes.data(), static_cast<int>(bytes.size())
    );
    if (image.data == nullptr) {
        return {};
    }
    const int longest = std::max(image.width, image.height);
    if (longest > max_cover_dimension) {
        const float scale =
            static_cast<float>(max_cover_dimension) / static_cast<float>(longest);
        ImageResize(
            &image,
            std::max(1, static_cast<int>(static_cast<float>(image.width) * scale)),
            std::max(1, static_cast<int>(static_cast<float>(image.height) * scale))
        );
    }
    return image;
}

Image fetch_or_load(const fetch_job &job)
{
    const std::string final_path = cache_file_path(job.key, ".img");
    if (final_path.empty()) {
        return {};
    }
    if (file_is_image(final_path)) {
        return load_and_resize(final_path);
    }
    if (recent_miss_exists(job.key)) {
        return {};
    }
    const std::string part_path = final_path + ".part";
    for (const std::string &url : candidate_urls(job.platform, job.id)) {
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            if (stopping) {
                return {};
            }
        }
        (void)std::remove(part_path.c_str());
        if (download_url(url, part_path) && file_is_image(part_path)) {
            if (std::rename(part_path.c_str(), final_path.c_str()) == 0) {
                return load_and_resize(final_path);
            }
        }
        (void)std::remove(part_path.c_str());
    }
    write_miss_marker(job.key);
    return {};
}

void worker_loop()
{
    for (;;) {
        fetch_job job;
        {
            std::unique_lock<std::mutex> lock(state_mutex);
            queue_cv.wait(lock, [] { return stopping || !job_queue.empty(); });
            if (stopping) {
                return;
            }
            job = std::move(job_queue.front());
            job_queue.pop();
        }
        Image image = fetch_or_load(job);
        std::lock_guard<std::mutex> lock(state_mutex);
        if (stopping) {
            if (image.data != nullptr) {
                UnloadImage(image);
            }
            return;
        }
        auto it = entries.find(job.key);
        if (it == entries.end()) {
            if (image.data != nullptr) {
                UnloadImage(image);
            }
            continue;
        }
        if (image.data != nullptr) {
            it->second.image = image;
            it->second.state = entry::status::decoded;
        } else {
            it->second.state = entry::status::missing;
        }
    }
}

void ensure_worker_started_locked()
{
    if (!worker_running) {
        stopping = false;
        worker = std::thread(worker_loop);
        worker_running = true;
    }
}

}

const Texture2D *for_disc(gdox_media_platform platform, const char *media_id)
{
    const std::string key = cache_key(platform, media_id);
    if (key.empty()) {
        return nullptr;
    }

    Image ready_image{};
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        auto [it, inserted] = entries.try_emplace(key);
        if (inserted) {
            ensure_worker_started_locked();
            job_queue.push(fetch_job{key, platform, std::string(media_id)});
            queue_cv.notify_one();
            return nullptr;
        }
        if (it->second.state == entry::status::ready) {
            return &it->second.texture;
        }
        if (it->second.state != entry::status::decoded) {
            return nullptr;
        }
        ready_image = it->second.image;
        it->second.image = {};
    }

    Texture2D texture = LoadTextureFromImage(ready_image);
    UnloadImage(ready_image);
    std::lock_guard<std::mutex> lock(state_mutex);
    auto it = entries.find(key);
    if (it == entries.end()) {
        if (texture.id != 0U) {
            UnloadTexture(texture);
        }
        return nullptr;
    }
    if (texture.id == 0U) {
        it->second.state = entry::status::missing;
        return nullptr;
    }
    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    it->second.texture = texture;
    it->second.state = entry::status::ready;
    return &it->second.texture;
}

void shutdown()
{
    {
        std::lock_guard<std::mutex> lock(state_mutex);
        stopping = true;
        while (!job_queue.empty()) {
            job_queue.pop();
        }
    }
    queue_cv.notify_all();
    if (worker_running && worker.joinable()) {
        worker.join();
    }
    worker_running = false;
    std::lock_guard<std::mutex> lock(state_mutex);
    for (auto &[key, item] : entries) {
        if (item.image.data != nullptr) {
            UnloadImage(item.image);
        }
        if (item.state == entry::status::ready && item.texture.id != 0U) {
            UnloadTexture(item.texture);
        }
    }
    entries.clear();
    stopping = false;
}

}
