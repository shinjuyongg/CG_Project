#include <GL/glut.h>
#include <GL/glu.h>
#include <GL/freeglut.h>
#include <windows.h>
#include <mmsystem.h>
#include <cwchar>
#pragma comment(lib, "winmm.lib")
#include <wincrypt.h>
#include <cstdint>
#include <algorithm>
#include <functional>
#pragma comment(lib,"advapi32.lib")
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <map>
#include <sstream>
#include <string>
#include <vector>

// ============================================================
// TITANIC : LOST SHIP - 2층 수중 난파선 탈출 게임
// Visual Studio + FreeGLUT / OpenGL 고정 기능 파이프라인
//
// 조작:
//   마우스       : 1인칭 시점 회전
//   W / S        : 전진 / 후진
//   A / D        : 좌우 이동
//   SHIFT        : 달리기
//   F            : 손전등 켜기 / 끄기
//   조명          : 수중 안개 + 바닥 코스틱 + 기포/부유 입자 (자동)
//   SPACE        : 점프 (계단 발판을 한 칸씩 오르기)
//   E            : 상호작용 / 잠수정 탑승
//   T            : 1층 계단 앞 / 2층 잠수정 앞으로 순간이동
//   R            : 게임 재시작
//   ESC          : 종료
//
// 맵 크기: 1층 30행 x 15열, 2층 15행 x 15열 (셀 크기 2.0)
// 1층: 보물 3개 수집 -> 외벽에 붙은 계단 개방
// 2층: 추격 NPC를 피해 구조 잠수정에 탑승해 탈출
// ============================================================

const int FLOOR1_ROWS = 30;
const int FLOOR1_COLS = 15;
const int FLOOR2_ROWS = 15;
const int FLOOR2_COLS = 15;
const int STAIR_ROW = 27;
const int STAIR_COL = 13;

const char* floor1[FLOOR1_ROWS] = {
    "###############",
    "#S......#.....#",
    "#.......#.....#",
    "###.#.#.##.####",
    "#...#.#..#.#..#",
    "#...#K##.#.#..#",
    "########.#.#..#",
    "#..#..........#",
    "#..#.#######..#",
    "#..#.....#.#..#",
    "#....###.#.#..#",
    "#..#K#.#.#....#",
    "#..###.#.######",
    "#..#..........#",
    "####.###.###..#",
    "#....#.....#..#",
    "#..###.###.#..#",
    "#..#.#.###.#..#",
    "#..#.......#..#",
    "#..#.####.##..#",
    "#..#.#..#.#...#",
    "##.#.#.##.#####",
    "#....#.#......#",
    "#..###.#.###..#",
    "#..#...#.#....#",
    "#..#.###.#K#..#",
    "#..#..#########",
    "#............U.",
    "#.............#",
    "###############"
};

const char* floor2[FLOOR2_ROWS] = {
    "###############",
    "#S.#..........#",
    "#..#..........#",
    "#..#..######..#",
    "#..#...#.#.#..#",
    "#..#.###.#.#..#",
    "#..#.......#..#",
    "#..#####.###..#",
    "#..#.....#.#..#",
    "#..###.###.#.E#",
    "#..#.......#..#",
    "#..#..#########",
    "#.............#",
    "#.............#",
    "###############"
};

const float CELL = 2.0f;
const int STAIR_ROWS = 1;
const float STAIR_WIDTH = STAIR_ROWS * CELL;
const int STAIR_STEP_COUNT = 17;
const float STAIR_RUN = 0.43f;
const float STAIR_START_OFFSET = -4.55f;
const float STAIR_LANDING_OFFSET = STAIR_START_OFFSET + STAIR_RUN * (STAIR_STEP_COUNT - 1) + 0.20f;
const float FLOOR1_WALL_HEIGHT = 2.0f * CELL;
const float FLOOR2_WALL_HEIGHT = 2.8f;
const float PLAYER_RADIUS = 0.23f;
const float MOVE_SPEED = 2.1f;
const float DASH_SPEED = 3.8f;
const float STAIR_HOP_SPEED = 3.8f;
const float JUMP_SPEED = 3.55f;
const float JUMP_ASCENT_GRAVITY = 8.0f;
// Raise the standing camera by the original jump's peak displacement.
const float STANDING_EYE_HEIGHT = 0.78f + JUMP_SPEED * JUMP_SPEED / (2.0f * JUMP_ASCENT_GRAVITY);
const float PI = 3.14159265358979323846f;
const float FLOOR2_Y = FLOOR1_WALL_HEIGHT + 0.55f;

// 2층 마지막 E 타일에 배치되는 구조용 소형 잠수정의 중심 좌표
constexpr int RESCUE_ROW = 9, RESCUE_COL = 13;
const float RESCUE_SUB_X = (RESCUE_COL + 0.5f) * CELL;
const float RESCUE_SUB_Z = (RESCUE_ROW + 0.5f) * CELL;
const float NPC_SPAWN_X = 6.5f * CELL, NPC_SPAWN_Z = 4.5f * CELL;

float playerX = 3.0f, playerZ = 3.0f;
float playerAngle = 0.0f, cameraPitch = 0.0f;
float playerJumpHeight = 0.0f, playerJumpVelocity = 0.0f;
float playerStairHeight = 0.0f;
float stairWalkPhase = 0.0f;
bool jumpKeyWasDown = false;
bool stairHop = false;
float stairHopTargetX = 0.0f;
float mouseSensitivity = 0.0028f;
int currentFloor = 1;
float wallHeight() { return currentFloor == 1 ? FLOOR1_WALL_HEIGHT : FLOOR2_WALL_HEIGHT; }
int windowWidth = 1100, windowHeight = 760;
bool ignoreNextMouseMove = true;
bool flashlightOn = false;
bool gameWon = false, gameLost = false;
bool submarineBoarded = false;
float submarineBoardingStartTime = -1.0f;
bool stairUnlocked = false;
bool messageVisible = true;
bool tabMissionHeld = false;
float missionIntroStartTime = -1.0f;
char messageText[128] = "Find all 3 treasures in the cargo deck.";

bool keyW = false, keyA = false, keyS = false, keyD = false;
int lastMovementTime = 0;
int treasureCount = 0;
const int TOTAL_TREASURES = 3;

float npcX = NPC_SPAWN_X, npcZ = NPC_SPAWN_Z;
const float NPC_CHASE_SPEED = DASH_SPEED * 0.60f;
const float NPC_SIGHT_RANGE = 5.0f * CELL;
const float NPC_WALL_CLEARANCE = 0.32f;
const float NPC_CATCH_DISTANCE = 0.78f;
bool npcHunting = false;
float npcWalkTime = 0.0f;
float npcFacingAngle = 0.0f;
float gameStartTime = 0.0f;
bool oxygenDepleted = false;
// 산소는 1층 120초, 2층 60초이며 층에 진입할 때 해당 층의 시간으로 다시 시작한다.
float oxygenStartTime = 0.0f;
const float FLOOR1_OXYGEN_LIMIT = 120.0f;
const float FLOOR2_OXYGEN_LIMIT = 60.0f;
const int FLOOR2_START_OXYGEN_PERCENT = 60;


GLUquadric* quadric = NULL;

namespace audio {
    std::wstring findFile(const wchar_t* name)
    {
        wchar_t exe[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring dir;
        if (n && n < MAX_PATH) {
            dir.assign(exe, n);
            dir.resize(dir.find_last_of(L"/\\") + 1);
        }
        for (const auto& prefix : std::vector<std::wstring>{ L"", dir, dir + L"../", dir + L"../../" }) {
            const std::wstring path = prefix + name;
            DWORD flags = GetFileAttributesW(path.c_str());
            if (flags == INVALID_FILE_ATTRIBUTES || (flags & FILE_ATTRIBUTE_DIRECTORY)) continue;
            wchar_t full[MAX_PATH];
            DWORD len = GetFullPathNameW(path.c_str(), MAX_PATH, full, nullptr);
            if (len && len < MAX_PATH) return full;
        }
        std::fwprintf(stderr, L"[Audio] Missing: %ls\n", name);
        return {};
    }

    bool command(const std::wstring& text)
    {
        MCIERROR error = mciSendStringW(text.c_str(), nullptr, 0, nullptr);
        if (!error) return true;
        wchar_t message[256] = {};
        mciGetErrorStringW(error, message, 256);
        std::fwprintf(stderr, L"[Audio] %ls: %ls\n", text.c_str(), message);
        return false;
    }

    struct Track {
        const wchar_t* file;
        const wchar_t* alias;
        bool ready = false;

        void open() {
            const auto path = findFile(file);
            if (!path.empty())
                ready = command(L"open \"" + path + L"\" type mpegvideo alias " + alias);
        }
        void stop() const {
            if (ready) command(std::wstring(L"stop ") + alias);
        }
        void play(bool loop) const {
            if (ready) command(std::wstring(L"play ") + alias + L" from 0" + (loop ? L" repeat" : L""));
        }
        void setPlaybackSpeed(int perThousand) const {
            if (ready) command(std::wstring(L"set ") + alias + L" speed " + std::to_wstring(perThousand));
        }
        void volume(int level) const {
            if (ready) command(std::wstring(L"setaudio ") + alias + L" volume to " + std::to_wstring(level));
        }
        void close() {
            if (ready) command(std::wstring(L"close ") + alias);
            ready = false;
        }
    };

    Track deck1{ L"1층배경음.mp3", L"floor1Bgm" };
    Track deck2{ L"2층배경음.mp3", L"floor2Bgm" };
    Track treasure{ L"보물효과음4.mp3", L"treasureSfx" };
    Track ascent{ L"잠수함타고올라가는효과음.mp3", L"ascentBgm" };
    std::wstring spottedFile;
    float cueTime = -1.f;
    int lastVolume = 1000;

    void stopEffects()
    {
        treasure.stop();
        PlaySoundW(nullptr, nullptr, 0);
    }

    void shutdown()
    {
        stopEffects();
        for (auto* track : { &deck1, &deck2, &treasure, &ascent }) track->close();
    }

    void initialize()
    {
        for (auto* track : { &deck1, &deck2, &treasure, &ascent }) track->open();
        spottedFile = findFile(L"괴물등장효과음.wav");
        std::atexit(shutdown);
    }

    void enterDeck(int floor)
    {
        cueTime = -1.f;
        stopEffects();
        ascent.stop();
        if (floor == 1) {
            deck2.stop();
            deck1.play(true);
        }
        else {
            deck1.stop();
            lastVolume = 1000;
            deck2.volume(1000);
            deck2.setPlaybackSpeed(1000);
            deck2.play(true);
        }
    }

    void startChase()
    {
        deck2.setPlaybackSpeed(1300);
        if (!spottedFile.empty() && PlaySoundW(spottedFile.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT))
            cueTime = 0.f;
    }

    void updateChase(float dt)
    {
        if (cueTime < 0.f) return;
        cueTime += dt;
        constexpr float fadeOut = 0.18f, hold = 0.42f, fadeIn = 1.35f;
        constexpr int quiet = 260, full = 1000;
        int level;
        if (cueTime < fadeOut)
            level = int(full + (quiet - full) * cueTime / fadeOut);
        else if (cueTime < fadeOut + hold)
            level = quiet;
        else if (cueTime < fadeOut + hold + fadeIn)
            level = int(quiet + (full - quiet) * (cueTime - fadeOut - hold) / fadeIn);
        else {
            level = full;
            cueTime = -1.f;
        }
        if (abs(level - lastVolume) >= 8 || (level == full && lastVolume != full)) {
            deck2.volume(level);
            lastVolume = level;
        }
    }

    void board()
    {
        cueTime = -1.f;
        stopEffects();
        deck2.stop();
        ascent.play(true);
    }
} // namespace audio

// ============================================================
// SOR OBJ 모델 배치 설정
// 좌표는 미로의 월드 좌표가 아니라 row/col 타일 기준으로 지정한다.
// 기본 설정에서는 통로에 OBJ 모델을 배치하지 않는다.
// ============================================================
const int SOR_MODEL_FLOOR = 0;       // 0: 배치 안 함, 1 또는 2: 배치할 층
const int SOR_MODEL_ROW = 9;         // 미로 행(row), 위에서부터 0
const int SOR_MODEL_COL = 6;         // 미로 열(col), 왼쪽부터 0
const float SOR_MODEL_SCALE = 0.55f; // 모델 크기
const float SOR_MODEL_ROTATION_Y = 0.0f; // Y축 회전 각도

// Before the game callbacks are installed, let FreeGLUT service window
// messages between loading batches. All OpenGL work stays on this thread.
namespace startup {
    bool active = false;
    const char* stage = "Preparing decks";
    float progress = 0.f;
    int lastRefresh = -100;

    void display() {
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix(); glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix(); glLoadIdentity();
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_LIGHTING);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_FOG);
        glClearColor(0.025f, 0.075f, 0.09f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glColor3f(0.11f, 0.21f, 0.25f);
        glRectf(-0.45f, -0.03f, 0.45f, -0.015f);
        glColor3f(0.28f, 0.86f, 0.80f);
        glRectf(-0.45f, -0.03f, -0.45f + 0.9f * progress, -0.015f);
        char status[128];
        sprintf_s(status, "Loading  /  %s   %d%%", stage, int(progress * 100.f));
        glColor3f(0.9f, 0.97f, 1.f);
        glRasterPos2f(-0.45f, 0.03f);
        for (const char* p = status; *p; ++p) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *p);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopAttrib();
        glutSwapBuffers();
    }

    void update(const char* label, float fraction) {
        if (!active) return;
        const int now = glutGet(GLUT_ELAPSED_TIME);
        if (now - lastRefresh < 60 && stage == label) return;
        stage = label;
        progress = fmaxf(progress, fminf(1.f, fraction));
        lastRefresh = now;
        glutPostRedisplay();
        glutMainLoopEvent();
        if (!glutGetWindow()) std::exit(0);
    }
}

namespace wallPhoto {
    struct Material {
        std::string name, map;
        float kd[3] = { 0.7f, 0.7f, 0.7f };
        GLuint texture = 0;
    };
    std::vector<Material> materials;
    int slotFor(const std::string& name) {
        for (size_t i = 0; i < materials.size(); ++i)
            if (materials[i].name == name) return static_cast<int>(i);
        return -1;
    }
    const char* previewPhoto(const std::string& material) {
        // Only used for the supplied Arnold export when no explicit map_Kd or named image exists.
        struct Choice { const char* group; const char* image; };
        static const Choice choices[] = {
            { "aiStandardSurface1SG", "KakaoTalk_20261203_222949264_02.jpg" },
            { "aiStandardSurface2SG", "Metal007_4K-JPG_Color.jpg" },
            { "aiStandardSurface4SG", "KakaoTalk_20261203_222949264_01.jpg" },
            { "aiStandardSurface5SG", "KakaoTalk_20261203_222949264_06.jpg" },
            { "aiStandardSurface6SG", "Wood062_4K-JPG_Color.jpg" },
            { "aiStandardSurface7SG", "KakaoTalk_20261203_222949264_03.jpg" },
            { "aiStandardSurface8SG", "KakaoTalk_20261203_222949264_05.jpg" },
            { "aiStandardSurface9SG", "KakaoTalk_20261203_222949264_07.jpg" },
            { "aiStandardSurface10SG", "KakaoTalk_20261203_222949264_04.jpg" },
            { "initialShadingGroup", "KakaoTalk_20261203_222949264.jpg" },
        };
        for (const auto& c : choices) if (material == c.group) return c.image;
        return nullptr;
    }
}
struct SOR_Triangle {
    int material;
    float uv[3][2];
    float v[3][3];
    float n[3][3];
};
std::vector<SOR_Triangle> sorTriangles;
bool sorModelLoaded = false;

// Disk copies use the source SHA-256, the material-slot order and a format
// version. They may be deleted at any time. An incomplete write is never read.
namespace assetCache {
    struct Key {
        std::wstring local, bundled;
        Key(const std::wstring& path, const std::string& variant) {
            std::ifstream src(path.c_str(), std::ios::binary);
            if (!src) return;
            HCRYPTPROV provider = 0;
            HCRYPTHASH hash = 0;
            if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return;
            bool ok = CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash) != FALSE;
            if (ok) ok = CryptHashData(hash, reinterpret_cast<const BYTE*>(variant.data()), DWORD(variant.size()), 0) != FALSE;
            std::vector<BYTE> buf(256 * 1024);
            while (ok && src) {
                src.read(reinterpret_cast<char*>(buf.data()), buf.size());
                DWORD n = DWORD(src.gcount());
                if (n) ok = CryptHashData(hash, buf.data(), n, 0) != FALSE;
            }
            BYTE digest[32]; DWORD size = sizeof(digest);
            ok = ok && src.eof() && !src.bad() && CryptGetHashParam(hash, HP_HASHVAL, digest, &size, 0);
            if (hash) CryptDestroyHash(hash);
            CryptReleaseContext(provider, 0);
            if (!ok) return;
            const wchar_t* digits = L"0123456789abcdef";
            std::wstring name = L"deck1-v1-";
            for (BYTE b : digest) { name += digits[b >> 4]; name += digits[b & 15]; }
            name += L".bin";
            bundled = path.substr(0, path.find_last_of(L"/\\") + 1) + L"deck1_cache\\" + name;
            wchar_t temp[MAX_PATH];
            DWORD len = GetTempPathW(MAX_PATH, temp);
            if (len && len < MAX_PATH) {
                std::wstring dir = std::wstring(temp) + L"TitanicLostShip";
                if (CreateDirectoryW(dir.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS)
                    local = dir + L"\\" + name;
            }
        }
        template<class Writer> void save(Writer write) const {
            if (local.empty()) return;
            std::wstring tmp = local + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
            std::ofstream out(tmp.c_str(), std::ios::binary | std::ios::trunc);
            if (!out) return;
            write(out);
            out.close();
            if (!out || !MoveFileExW(tmp.c_str(), local.c_str(), MOVEFILE_REPLACE_EXISTING))
                DeleteFileW(tmp.c_str());
        }
    };

    struct Header { unsigned int tag, first, second; };
    const unsigned int textureTag = 0x31584554, meshTag = 0x3148534d;

    bool readMesh(const Key& key, std::vector<SOR_Triangle>& triangles, std::vector<size_t>& parts) {
        for (const auto* path : { &key.local,&key.bundled }) {
            std::ifstream in(path->c_str(), std::ios::binary | std::ios::ate);
            if (!in) continue;
            const auto size = in.tellg(); in.seekg(0);
            Header h{};
            if (!in.read(reinterpret_cast<char*>(&h), sizeof(h)) || h.tag != meshTag ||
                !h.first || h.first > 3000000 || h.second<2 || h.second>h.first + 1 ||
                size != std::streamoff(sizeof(h) + uint64_t(h.first) * sizeof(SOR_Triangle) + uint64_t(h.second) * 4)) continue;
            triangles.resize(h.first);
            std::vector<uint32_t> ranges(h.second);
            if (in.read(reinterpret_cast<char*>(ranges.data()), ranges.size() * 4) &&
                ranges.front() == 0 && ranges.back() == h.first &&
                std::adjacent_find(ranges.begin(), ranges.end(), std::greater_equal<uint32_t>()) == ranges.end() &&
                in.read(reinterpret_cast<char*>(triangles.data()), triangles.size() * sizeof(SOR_Triangle))) {
                const int slots = int(wallPhoto::materials.size());
                if (std::all_of(triangles.begin(), triangles.end(), [slots](const SOR_Triangle& t) {
                    return t.material >= -1 && t.material < slots;
                    })) {
                    parts.assign(ranges.begin(), ranges.end()); return true;
                }
            }
            triangles.clear();
        }
        return false;
    }

    void writeMesh(const Key& key, const std::vector<SOR_Triangle>& triangles, const std::vector<size_t>& parts) {
        const Header h = { meshTag,static_cast<unsigned>(triangles.size()),static_cast<unsigned>(parts.size()) };
        key.save([&](std::ofstream& out) {
            std::vector<uint32_t> ranges(parts.begin(), parts.end());
            out.write(reinterpret_cast<const char*>(&h), sizeof(h));
            out.write(reinterpret_cast<const char*>(ranges.data()), ranges.size() * 4);
            out.write(reinterpret_cast<const char*>(triangles.data()), triangles.size() * sizeof(SOR_Triangle));
            });
    }
}

int resolveObjIndex(int index, int count)
{
    return (index > 0) ? index - 1 : count + index;
}

void updateHullProgress(int floor, const char* label, float progress)
{
    startup::update(label, floor == 1 ? 0.72f * progress : 0.69f + 0.27f * progress);
}

bool readObjTriangles(const wchar_t* filename, std::vector<SOR_Triangle>& triangles, std::vector<size_t>* parts = nullptr, int floor = 1)
{
    FILE* raw = nullptr;
    if (_wfopen_s(&raw, filename, L"rb") != 0) return false;
    std::unique_ptr<FILE, decltype(&fclose)> file(raw, &fclose);
    _fseeki64(raw, 0, SEEK_END);
    const auto bytes = _ftelli64(raw);
    rewind(raw);

    std::vector<float> vertices;
    std::vector<float> normals, texcoords;
    int material = -1;
    std::string line;

    if (parts) {
        parts->push_back(0);
        if (bytes > 0) triangles.reserve(size_t(bytes / 96));
    }
    std::vector<int> vi, ni, ti;
    // Read ordinary OBJ lines directly, keeping long polygon records intact.
    char buffer[2048];
    unsigned int records = 0;
    while (fgets(buffer, sizeof(buffer), raw)) {
        if (parts && (records++ % 8192 == 0) && bytes > 0) {
            float fraction = float(_ftelli64(raw)) / float(bytes);
            updateHullProgress(floor, floor == 1 ? "Deck 1 model" : "Deck 2 model", 0.38f + 0.48f * fraction);
        }
        const char* p = buffer;
        if (!strchr(buffer, '\n')) {
            line = buffer;
            while (fgets(buffer, sizeof(buffer), raw)) {
                line += buffer;
                if (strchr(buffer, '\n')) break;
            }
            p = line.c_str();
        }
        while (*p == ' ' || *p == '\t') ++p;
        if (parts && *p == 'g' && p[1] == ' ' && parts->back() != triangles.size())
            parts->push_back(triangles.size());
        if (*p == 'v') {
            std::vector<float>* dest = &vertices;
            int count = 3;
            ++p;
            if (*p == 'n') { ++p; dest = &normals; }
            else if (*p == 't') { ++p; dest = &texcoords; count = 2; }
            if (*p != ' ' && *p != '\t') continue;
            float values[3] = {};
            int k = 0;
            for (; k < count; ++k) {
                char* next = nullptr;
                values[k] = std::strtof(p, &next);
                if (next == p) break;
                p = next;
            }
            if (k == count)
                for (int i = 0; i < count; ++i) dest->push_back(values[i]);
        }
        else if (std::strncmp(p, "usemtl", 6) == 0) {
            std::istringstream input(p + 6);
            std::string name; input >> name;
            material = wallPhoto::slotFor(name);
        }
        else if (*p == 'f' && (p[1] == ' ' || p[1] == '\t')) {
            ++p;
            vi.clear(); ni.clear(); ti.clear();
            while (*p) {
                char* next = nullptr;
                int v = std::strtol(p, &next, 10);
                if (!v || next == p) break;
                p = next;
                int t = 0, n = 0;
                if (*p == '/') {
                    t = std::strtol(p + 1, &next, 10);
                    p = next;
                    if (*p == '/') { n = std::strtol(p + 1, &next, 10); p = next; }
                }
                vi.push_back(resolveObjIndex(v, int(vertices.size() / 3)));
                ti.push_back(t ? resolveObjIndex(t, int(texcoords.size() / 2)) : -1);
                ni.push_back(n ? resolveObjIndex(n, int(normals.size() / 3)) : -1);
            }

            // 다각형 면도 삼각형 팬 방식으로 변환
            for (size_t k = 1; k + 1 < vi.size(); ++k) {
                int ids[3] = { vi[0], vi[k], vi[k + 1] };
                int nids[3] = { ni[0], ni[k], ni[k + 1] };
                const int count = static_cast<int>(vertices.size() / 3);
                if (ids[0] < 0 || ids[0] >= count || ids[1] < 0 || ids[1] >= count ||
                    ids[2] < 0 || ids[2] >= count) continue;
                SOR_Triangle tri = {};
                tri.material = material;
                const int uvIndices[] = { ti[0], ti[k], ti[k + 1] };
                for (int a = 0; a < 3; ++a) {
                    int vi3 = ids[a] * 3;
                    for (int c = 0; c < 3; ++c)
                        tri.v[a][c] = vertices[vi3 + c];

                    if (nids[a] >= 0 && nids[a] * 3 + 2 < (int)normals.size()) {
                        int ni3 = nids[a] * 3;
                        for (int c = 0; c < 3; ++c)
                            tri.n[a][c] = normals[ni3 + c];
                    }
                    else {
                        tri.n[a][0] = tri.n[a][1] = tri.n[a][2] = 0.0f;
                    }
                }

                // OBJ에 법선이 없으면 면 법선을 계산
                if (nids[0] < 0 || nids[1] < 0 || nids[2] < 0) {
                    float ax = tri.v[1][0] - tri.v[0][0];
                    float ay = tri.v[1][1] - tri.v[0][1];
                    float az = tri.v[1][2] - tri.v[0][2];
                    float bx = tri.v[2][0] - tri.v[0][0];
                    float by = tri.v[2][1] - tri.v[0][1];
                    float bz = tri.v[2][2] - tri.v[0][2];
                    float nx = ay * bz - az * by;
                    float ny = az * bx - ax * bz;
                    float nz = ax * by - ay * bx;
                    float len = sqrtf(nx * nx + ny * ny + nz * nz);
                    if (len > 0.00001f) { nx /= len; ny /= len; nz /= len; }
                    for (int a = 0; a < 3; ++a) {
                        tri.n[a][0] = nx; tri.n[a][1] = ny; tri.n[a][2] = nz;
                    }
                }
                // Use Maya UVs where available. Project missing UVs onto the dominant face plane.
                const float nx = fabsf(tri.n[0][0] + tri.n[1][0] + tri.n[2][0]);
                const float ny = fabsf(tri.n[0][1] + tri.n[1][1] + tri.n[2][1]);
                const float nz = fabsf(tri.n[0][2] + tri.n[1][2] + tri.n[2][2]);
                for (int i = 0; i < 3; ++i) {
                    const int index = uvIndices[i];
                    if (index >= 0 && index < int(texcoords.size() / 2)) {
                        tri.uv[i][0] = texcoords[2 * index];
                        tri.uv[i][1] = texcoords[2 * index + 1];
                    }
                    else {
                        const float* p = tri.v[i];
                        tri.uv[i][0] = (nx >= ny && nx >= nz ? p[2] : p[0]) * 1.6f;
                        tri.uv[i][1] = (ny > nx && ny >= nz ? p[2] : p[1]) * 1.6f;
                    }
                }
                triangles.push_back(tri);
            }
        }
    }
    if (parts && parts->back() != triangles.size()) parts->push_back(triangles.size());
    return !triangles.empty();
}

void getSORModelPosition(float& x, float& z)
{
    x = SOR_MODEL_COL * CELL + CELL * 0.5f;
    z = SOR_MODEL_ROW * CELL + CELL * 0.5f;
}

void drawSORModel(float floorY)
{
    if (!sorModelLoaded || currentFloor != SOR_MODEL_FLOOR) return;

    float x, z;
    getSORModelPosition(x, z);

    glPushMatrix();
    // OBJ 원점은 모델 중심 근처이며 최저 Y=-0.875이므로 바닥에 닿도록 보정
    glTranslatef(x, floorY + 0.875f * SOR_MODEL_SCALE, z);
    glRotatef(SOR_MODEL_ROTATION_Y, 0.0f, 1.0f, 0.0f);
    glScalef(SOR_MODEL_SCALE, SOR_MODEL_SCALE, SOR_MODEL_SCALE);

    GLfloat matA[] = { 0.035f, 0.075f, 0.070f, 1.0f };
    GLfloat matD[] = { 0.16f, 0.31f, 0.27f, 1.0f };
    GLfloat matS[] = { 0.22f, 0.28f, 0.24f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, matA);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, matD);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, matS);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 18.0f);

    glBegin(GL_TRIANGLES);
    for (size_t i = 0; i < sorTriangles.size(); ++i) {
        for (int a = 0; a < 3; ++a) {
            glNormal3fv(sorTriangles[i].n[a]);
            glVertex3fv(sorTriangles[i].v[a]);
        }
    }
    glEnd();
    glPopMatrix();
}


// 함수 전방 선언: 아래 파티클 함수에서 먼저 사용됨
float getElapsedSeconds();
float getFloorY();

// ------------------------------------------------------------
// 수중 기포(420개) 및 부유 입자(260개) 시스템
// ------------------------------------------------------------
const int BUBBLE_COUNT = 420;
const int DUST_COUNT = 260;
struct WaterBubble {
    float x, z, y;
    float speed, radius, phase, drift;
    int floor;
};
struct WaterDust {
    float x, y, z;
    float speed, phase, size;
    int floor;
};
WaterBubble waterBubbles[BUBBLE_COUNT];
WaterDust waterDust[DUST_COUNT];

float randomRange(float low, float high)
{
    return low + (high - low) * ((float)rand() / (float)RAND_MAX);
}

void placeInWalkableCell(float& x, float& z, int floorNumber)
{
    const char** maze = (floorNumber == 1) ? floor1 : floor2;
    int rows = (floorNumber == 1) ? FLOOR1_ROWS : FLOOR2_ROWS;
    int cols = (floorNumber == 1) ? FLOOR1_COLS : FLOOR2_COLS;
    for (int attempt = 0; attempt < 100; ++attempt) {
        int r = 1 + rand() % (rows - 2);
        int c = 1 + rand() % (cols - 2);
        if (maze[r][c] != '#') {
            x = c * CELL + CELL * 0.5f + randomRange(-0.48f, 0.48f);
            z = r * CELL + CELL * 0.5f + randomRange(-0.48f, 0.48f);
            return;
        }
    }
    x = CELL * 1.5f;
    z = CELL * 1.5f;
}

void initializeWaterParticles()
{
    srand(20261126);
    for (int i = 0; i < BUBBLE_COUNT; ++i) {
        waterBubbles[i].floor = (rand() % 2) + 1;
        placeInWalkableCell(waterBubbles[i].x, waterBubbles[i].z, waterBubbles[i].floor);
        waterBubbles[i].y = randomRange(0.08f, wallHeight() + 0.2f);
        waterBubbles[i].speed = randomRange(0.30f, 0.72f);
        waterBubbles[i].radius = randomRange(0.028f, 0.072f);
        waterBubbles[i].phase = randomRange(0.0f, 6.28318f);
        waterBubbles[i].drift = randomRange(0.035f, 0.13f);
    }
    for (int i = 0; i < DUST_COUNT; ++i) {
        waterDust[i].floor = (rand() % 2) + 1;
        placeInWalkableCell(waterDust[i].x, waterDust[i].z, waterDust[i].floor);
        waterDust[i].y = randomRange(0.15f, wallHeight() + 0.25f);
        waterDust[i].speed = randomRange(0.025f, 0.11f);
        waterDust[i].phase = randomRange(0.0f, 6.28318f);
        waterDust[i].size = randomRange(1.0f, 2.5f);
    }
}

void updateWaterParticles(float dt)
{
    float t = getElapsedSeconds();
    for (int i = 0; i < BUBBLE_COUNT; ++i) {
        WaterBubble& b = waterBubbles[i];
        b.y += b.speed * dt;
        b.x += sinf(t * 1.25f + b.phase) * b.drift * dt;
        b.z += cosf(t * 0.9f + b.phase) * b.drift * dt;
        if (b.y > wallHeight() + 0.35f) {
            b.y = 0.05f;
            placeInWalkableCell(b.x, b.z, b.floor);
        }
    }
    for (int i = 0; i < DUST_COUNT; ++i) {
        WaterDust& d = waterDust[i];
        d.y += sinf(t * 0.55f + d.phase) * d.speed * dt;
        d.x += cosf(t * 0.7f + d.phase) * d.speed * 0.22f * dt;
        d.z += sinf(t * 0.8f + d.phase) * d.speed * 0.22f * dt;
        if (d.y < 0.12f) d.y = wallHeight();
        if (d.y > wallHeight() + 0.25f) d.y = 0.12f;
    }
}

void drawWaterParticles()
{
    float t = getElapsedSeconds();
    float floorY = getFloorY();
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_POINT_BIT | GL_CURRENT_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 작은 부유 먼지: 밝기를 낮춰 어두운 심해 분위기를 유지
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < DUST_COUNT; ++i) {
        WaterDust& d = waterDust[i];
        if (d.floor != currentFloor) continue;
        float pulse = 0.45f + 0.35f * (0.5f + 0.5f * sinf(t * 1.7f + d.phase));
        glColor4f(0.48f, 0.66f, 0.67f, pulse * 0.34f);
        glVertex3f(d.x, floorY + d.y, d.z);
    }
    glEnd();

    // 반투명한 작은 구체와 하이라이트로 기포 표현
    for (int i = 0; i < BUBBLE_COUNT; ++i) {
        WaterBubble& b = waterBubbles[i];
        if (b.floor != currentFloor) continue;
        float bobX = b.x + sinf(t * 1.25f + b.phase) * b.drift * 0.35f;
        float bobZ = b.z + cosf(t * 0.9f + b.phase) * b.drift * 0.35f;
        float alpha = 0.20f + 0.10f * (0.5f + 0.5f * sinf(t * 2.0f + b.phase));
        glPushMatrix();
        glTranslatef(bobX, floorY + b.y, bobZ);
        glColor4f(0.48f, 0.76f, 0.79f, alpha);
        glutWireSphere(b.radius, 7, 5);
        glTranslatef(-b.radius * 0.28f, b.radius * 0.28f, b.radius * 0.72f);
        glPointSize(2.0f);
        glBegin(GL_POINTS);
        glColor4f(0.72f, 0.88f, 0.88f, alpha * 0.8f);
        glVertex3f(0.0f, 0.0f, 0.0f);
        glEnd();
        glPopMatrix();
    }
    glDepthMask(GL_TRUE);
    glPopAttrib();
}

// ------------------------------------------------------------
// 공통 유틸리티
// ------------------------------------------------------------
void setMaterial(float r, float g, float b, float shine = 18.0f)
{
    GLfloat color[] = { r, g, b, 1.0f };
    GLfloat spec[] = { 0.25f, 0.25f, 0.25f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, color);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shine);
}

void setIslandMaterial(float r, float g, float b, float er, float eg, float eb, float shine = 8.0f)
{
    GLfloat color[] = { r, g, b, 1.0f };
    GLfloat emission[] = { er, eg, eb, 1.0f };
    GLfloat spec[] = { 0.10f, 0.12f, 0.08f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, color);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emission);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shine);
}

void drawCube(float x, float y, float z,
    float sx, float sy, float sz,
    float r, float g, float b)
{
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    setMaterial(r, g, b);
    glutSolidCube(1.0f);
    glPopMatrix();
}

void drawText(float x, float y, const char* text)
{
    glRasterPos2f(x, y);
    for (const char* p = text; *p; ++p)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *p);
}

int getRows() { return currentFloor == 1 ? FLOOR1_ROWS : FLOOR2_ROWS; }
int getCols() { return currentFloor == 1 ? FLOOR1_COLS : FLOOR2_COLS; }
const char* getMazeRow(int row)
{
    return currentFloor == 1 ? floor1[row] : floor2[row];
}
float getFloorY() { return currentFloor == 1 ? 0.0f : FLOOR2_Y; }

float getElapsedSeconds()
{
    return glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
}

float getOxygenTimeLimit()
{
    return currentFloor == 1 ? FLOOR1_OXYGEN_LIMIT : FLOOR2_OXYGEN_LIMIT;
}

float getOxygenRemainingSeconds()
{
    float remaining = getOxygenTimeLimit() - (getElapsedSeconds() - oxygenStartTime);
    return remaining > 0.0f ? remaining : 0.0f;
}

int getOxygenPercent()
{
    const float limit = getOxygenTimeLimit();
    if (limit <= 0.0f) return 0;
    const int startPercent = currentFloor == 2 ? FLOOR2_START_OXYGEN_PERCENT : 100;
    const float fractionRemaining = fminf(1.0f, getOxygenRemainingSeconds() / limit);
    return static_cast<int>(ceilf(startPercent * fractionRemaining));
}

void setMessage(const char* text)
{
    strncpy_s(messageText, text, sizeof(messageText) - 1);
    messageVisible = true;
    glutPostRedisplay();
}

void findStartPosition(int floorNumber, float& x, float& z)
{
    if (floorNumber == 1) {
        x = 3.0f;
        z = 3.0f;
    }
    else {
        x = 3.0f;
        z = 3.0f;
    }
}

// Colored, triangulated OBJ models exported with positive vertex//normal indices.
namespace abyss {
    struct Point { float x, y, z; };
    struct Surface {
        std::string name;
        GLfloat color[4] = { 1,1,1,1 };
        GLfloat specular[4] = { 0,0,0,1 };
        GLfloat emission[4] = { 0,0,0,1 };
        GLfloat gloss = 0;
    };
    struct Triangle { int vertex[3], normal[3], material; };
    GLuint chest = 0, angler = 0;

    GLuint loadPair(const std::wstring& path) {
        std::ifstream obj((path + L".obj").c_str()), mtl((path + L".mtl").c_str());
        if (!obj || !mtl) return 0;
        std::vector<Surface> materials;
        std::vector<Point> vertices, normals;
        std::vector<Triangle> triangles;
        std::string line, type;
        while (std::getline(mtl, line)) {
            std::istringstream input(line);
            if (!(input >> type)) continue;
            if (type == "newmtl") {
                materials.emplace_back();
                input >> materials.back().name;
            }
            else if (!materials.empty()) {
                Surface& m = materials.back();
                GLfloat* value = type == "Kd" ? m.color : type == "Ke" ? m.emission : type == "Ks" ? m.specular : nullptr;
                if (value) input >> value[0] >> value[1] >> value[2];
                if (type == "Ns") input >> m.gloss;
            }
        }
        int material = -1;
        while (std::getline(obj, line)) {
            std::istringstream input(line);
            if (!(input >> type)) continue;
            if (type == "v" || type == "vn") {
                Point p;
                if (!(input >> p.x >> p.y >> p.z)) return 0;
                (type == "v" ? vertices : normals).push_back(p);
            }
            else if (type == "usemtl") {
                std::string name; input >> name;
                material = -1;
                for (size_t i = 0; i < materials.size(); ++i) {
                    if (materials[i].name == name) { material = static_cast<int>(i); break; }
                }
            }
            else if (type == "f") {
                Triangle t; t.material = material;
                if (material < 0) return 0;
                for (int i = 0; i < 3; ++i) {
                    char slash1, slash2;
                    if (!(input >> t.vertex[i] >> slash1 >> slash2 >> t.normal[i]) || slash1 != '/' || slash2 != '/') return 0;
                    if (t.vertex[i] < 1 || static_cast<size_t>(t.vertex[i]) > vertices.size() ||
                        t.normal[i] < 1 || static_cast<size_t>(t.normal[i]) > normals.size()) return 0;
                }
                triangles.push_back(t);
            }
        }
        if (triangles.empty()) return 0;
        GLuint list = glGenLists(1);
        if (!list) return 0;
        glNewList(list, GL_COMPILE);
        glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_COLOR_MATERIAL);
        glDisable(GL_CULL_FACE);
        glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
        // The meshes use opaque materials, so triangles can be batched by surface.
        for (size_t i = 0; i < materials.size(); ++i) {
            const Surface& m = materials[i];
            glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, m.color);
            glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, m.specular);
            glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, m.emission);
            glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, m.gloss);
            glBegin(GL_TRIANGLES);
            for (const Triangle& t : triangles) {
                if (t.material != static_cast<int>(i)) continue;
                for (int j = 0; j < 3; ++j) {
                    const Point& n = normals[t.normal[j] - 1];
                    const Point& v = vertices[t.vertex[j] - 1];
                    glNormal3f(n.x, n.y, n.z); glVertex3f(v.x, v.y, v.z);
                }
            }
            glEnd();
        }
        glPopAttrib();
        glEndList();
        return list;
    }

    GLuint load(const wchar_t* name) {
        std::wstring relative = std::wstring(L"models/") + name;
        GLuint result = loadPair(relative);
        wchar_t exe[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        if (!result && n > 0 && n < MAX_PATH) {
            std::wstring dir(exe, n);
            dir.resize(dir.find_last_of(L"/\\") + 1);
            for (const wchar_t* prefix : { L"", L"../", L"../../" }) {
                result = loadPair(dir + prefix + relative);
                if (result) break;
            }
        }
        if (!result) std::fprintf(stderr, "Could not load models/%ls.obj and .mtl\n", name);
        return result;
    }
}


void drawTreasureChest()
{
    if (abyss::chest) { glCallList(abyss::chest); return; }
    // 상자 본체
    drawCube(0.0f, 0.35f, 0.0f, 0.95f, 0.62f, 0.72f,
        0.30f, 0.16f, 0.055f);
    // 금속 테두리
    drawCube(0.0f, 0.36f, -0.37f, 1.0f, 0.09f, 0.055f,
        0.82f, 0.56f, 0.12f);
    drawCube(0.0f, 0.36f, 0.37f, 1.0f, 0.09f, 0.055f,
        0.82f, 0.56f, 0.12f);
    drawCube(-0.46f, 0.36f, 0.0f, 0.055f, 0.09f, 0.75f,
        0.82f, 0.56f, 0.12f);
    drawCube(0.46f, 0.36f, 0.0f, 0.055f, 0.09f, 0.75f,
        0.82f, 0.56f, 0.12f);
    // 보물의 금빛 효과
    glPushMatrix();
    glTranslatef(0.0f, 0.77f, 0.0f);
    glRotatef(90.0f, 1, 0, 0);
    setMaterial(1.0f, 0.72f, 0.12f, 75.0f);
    glutSolidTorus(0.045, 0.18, 12, 24);
    glPopMatrix();
}

// ------------------------------------------------------------
// 바닥과 벽: 오래된 철제 선박 내부 느낌
// ------------------------------------------------------------
GLuint wallTexture = 0;
GLuint steelFloorTexture = 0;

void drawDeckFloor(int rows, int cols, float floorY)
{
    const float repeatSize = 2.0f * CELL;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LIGHTING_BIT | GL_TEXTURE_BIT);
    glDisable(GL_COLOR_MATERIAL);
    if (steelFloorTexture) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, steelFloorTexture);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        setMaterial(0.90f, 0.90f, 0.90f, 18.0f);
        const GLfloat ambientFloor[] = { 0.38f, 0.38f, 0.38f, 1.0f };
        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, ambientFloor);
    }
    else {
        glDisable(GL_TEXTURE_2D);
        setMaterial(0.24f, 0.24f, 0.24f);
    }

    // The image's horizontal grain runs along the ship's Z axis on both decks.
    auto floorVertex = [&](float x, float z) {
        glTexCoord2f(z / repeatSize, x / repeatSize);
        glVertex3f(x, floorY, z);
        };
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            const float x = col * CELL, z = row * CELL;
            floorVertex(x, z);
            floorVertex(x, z + CELL);
            floorVertex(x + CELL, z + CELL);
            floorVertex(x + CELL, z);
        }
    }
    glEnd();
    glPopAttrib();
}

// Grade only the outer-wall props as their photos are uploaded. Keep the
// source grain and use warm pigments in the photo to locate the rust tones.
void gradeHullFixture(GLubyte* rgb)
{
    const float r = rgb[0], g = rgb[1], b = rgb[2];
    const float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    const float warmth = fminf(1.0f, fmaxf(0.0f, (r - 0.5f * (g + b) - 4.0f) / 52.0f));
    const float steel[3] = { 8.0f + 0.26f * luma, 15.0f + 0.41f * luma, 16.0f + 0.41f * luma };
    const float rust[3] = { 19.0f + 0.54f * luma, 12.0f + 0.31f * luma, 7.0f + 0.21f * luma };
    for (int channel = 0; channel < 3; ++channel) {
        const float patina = steel[channel] + warmth * (rust[channel] - steel[channel]);
        rgb[channel] = static_cast<GLubyte>(0.86f * patina + 0.14f * rgb[channel] + 0.5f);
    }
}

bool uploadRGB(int w, int h, const std::vector<GLubyte>& rgb, GLuint& texture)
{
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    const int status = gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    glPopClientAttrib();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (status == 0) return true;
    glDeleteTextures(1, &texture);
    texture = 0;
    return false;
}

bool uploadBitmap(Gdiplus::Bitmap& image, GLuint& texture, bool hullFixture, const assetCache::Key* key)
{
    if (image.GetLastStatus() != Gdiplus::Ok) return false;
    const int w = image.GetWidth(), h = image.GetHeight();
    Gdiplus::Rect rect(0, 0, w, h);
    Gdiplus::BitmapData data{};
    if (image.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat24bppRGB, &data) != Gdiplus::Ok)
        return false;
    std::vector<GLubyte> rgb(static_cast<size_t>(w) * h * 3);
    for (int y = 0; y < h; ++y) {
        const BYTE* src = static_cast<const BYTE*>(data.Scan0) + y * data.Stride;
        GLubyte* dst = rgb.data() + static_cast<size_t>(h - y - 1) * w * 3;
        for (int x = 0; x < w; ++x, src += 3, dst += 3) {
            dst[0] = src[2]; dst[1] = src[1]; dst[2] = src[0];
            if (hullFixture) gradeHullFixture(dst);
        }
    }
    image.UnlockBits(&data);
    if (!uploadRGB(w, h, rgb, texture)) return false;
    if (key) key->save([&](std::ofstream& out) {
        const assetCache::Header header = { assetCache::textureTag,unsigned(w),unsigned(h) };
        out.write(reinterpret_cast<const char*>(&header), sizeof(header));
        out.write(reinterpret_cast<const char*>(rgb.data()), rgb.size());
        });
    return true;
}

bool uploadTexture(const std::wstring& path, GLuint& texture, bool prop = false)
{
    std::unique_ptr<assetCache::Key> key;
    if (prop) {
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
        key.reset(new assetCache::Key(path, "hull RGB8 1024 rust v1"));
        for (const auto* candidate : { &key->local,&key->bundled }) {
            std::ifstream in(candidate->c_str(), std::ios::binary | std::ios::ate);
            if (!in) continue;
            const auto size = in.tellg(); in.seekg(0);
            assetCache::Header h{};
            if (!in.read(reinterpret_cast<char*>(&h), sizeof(h)) || h.tag != assetCache::textureTag ||
                !h.first || !h.second || h.first > 1024 || h.second > 1024) continue;
            std::vector<GLubyte> rgb(size_t(h.first) * h.second * 3);
            if (size == std::streamoff(sizeof(h) + rgb.size()) && in.read(reinterpret_cast<char*>(rgb.data()), rgb.size()))
                return uploadRGB(h.first, h.second, rgb, texture);
        }
    }
    Gdiplus::Bitmap image(path.c_str());
    if (image.GetLastStatus() != Gdiplus::Ok) return false;
    const UINT w = image.GetWidth(), h = image.GetHeight();
    if (prop && (w > 1024 || h > 1024)) {
        const float scale = 1024.0f / (w > h ? w : h);
        Gdiplus::Bitmap thumbnail(static_cast<int>(fmaxf(1.0f, w * scale)), static_cast<int>(fmaxf(1.0f, h * scale)), PixelFormat24bppRGB);
        {
            Gdiplus::Graphics g(&thumbnail);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            if (g.DrawImage(&image, 0, 0, (INT)thumbnail.GetWidth(), (INT)thumbnail.GetHeight()) != Gdiplus::Ok) return false;
        }
        return uploadBitmap(thumbnail, texture, prop, key.get());
    }
    return uploadBitmap(image, texture, prop, key.get());
}

void loadMazeTextures()
{
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return;
    std::wstring exeDir;
    wchar_t exe[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        exeDir.assign(exe, length);
        exeDir.resize(exeDir.find_last_of(L"\\/") + 1);
    }
    auto load = [&](const wchar_t* name, GLuint& texture) {
        if (uploadTexture(name, texture)) return;
        if (!exeDir.empty()) {
            for (const wchar_t* prefix : { L"", L"../", L"../../" })
                if (uploadTexture(exeDir + prefix + name, texture)) return;
        }
        std::fprintf(stderr, "Missing texture: %ls\n", name);
        };
    load(L"ship_wall.png", wallTexture);
    load(L"deck1_rusted_steel.png", steelFloorTexture);
    Gdiplus::GdiplusShutdown(token);
}

// Use deck coordinates so adjacent wall tiles share the same texture alignment.
void drawWallPanel(float x0, float x1, float y0, float y1, float z0, float z1, float floorY, bool includeBottom = true, unsigned faceMask = 63)
{
    const float height = wallHeight(), period = 2.0f * height;
    const float xs[] = { x0,x1 }, ys[] = { y0,y1 }, zs[] = { z0,z1 };
    const int faces[][4] = {
        { 0,2,3,1 },{ 4,5,7,6 },{ 0,4,6,2 },{ 1,3,7,5 },{ 2,6,7,3 },{ 0,1,5,4 }
    };
    const int normal[][3] = { { 0,0,-1 },{ 0,0,1 },{ -1,0,0 },{ 1,0,0 },{ 0,1,0 },{ 0,-1,0 } };
    glBegin(GL_QUADS);
    for (int face = 0; face < (includeBottom ? 6 : 5); ++face) {
        if (!(faceMask & (1u << face))) continue;
        const int* n = normal[face];
        glNormal3f(float(n[0]), float(n[1]), float(n[2]));
        for (int corner : faces[face]) {
            const float x = xs[corner & 1], y = ys[(corner >> 1) & 1], z = zs[corner >> 2];
            const float u = n[0] ? -n[0] * z : n[2] ? n[2] * x : x;
            const float v = n[1] ? z / height : y / height;
            glTexCoord2f(u / period, v);
            glVertex3f(x, floorY + y, z);
        }
    }
    glEnd();
}

namespace deckHull { bool drawPiercedTile(float x, float z, float floorY); }

void drawWall(float x, float z, float floorY)
{
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LIGHTING_BIT | GL_TEXTURE_BIT);
    glDisable(GL_COLOR_MATERIAL);
    glColor3f(1.0f, 1.0f, 1.0f);
    if (wallTexture) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, wallTexture);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        setMaterial(0.95f, 0.95f, 0.95f, 14.0f);
        const GLfloat ambientPaint[] = { 0.33f, 0.35f, 0.36f, 1.0f };
        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, ambientPaint);
    }
    else setMaterial(0.36f, 0.48f, 0.50f);
    const float height = wallHeight();
    const float x1 = x + CELL, z1 = z + CELL;
    if (!deckHull::drawPiercedTile(x, z, floorY))
        drawWallPanel(x, x1, 0, height, z, z1, floorY);
    glPopAttrib();
}

// 바닥에 물결처럼 움직이는 수중 코스틱(caustics) 패턴을 얹는다.
// 실제 굴절 시뮬레이션이 아닌, 애니메이션 격자광으로 물의 일렁임을 표현한다.
void drawWaterCaustics(float floorY)
{
    float t = getElapsedSeconds();
    int rows = getRows(), cols = getCols();

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    // 밝은 물빛이 기존 바닥 위에 더해지도록 가산 블렌딩
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            if (getMazeRow(r)[c] == '#') continue;

            float x0 = c * CELL, z0 = r * CELL;
            const int n = 18;

            for (int iz = 0; iz < n; ++iz) {
                float za = z0 + CELL * iz / n;
                float zb = z0 + CELL * (iz + 1) / n;
                glBegin(GL_TRIANGLE_STRIP);

                for (int ix = 0; ix <= n; ++ix) {
                    float x = x0 + CELL * ix / n;

                    for (int k = 0; k < 2; ++k) {
                        float z = (k == 0) ? za : zb;

                        // 넓고 부드러운 파동 + 빠르게 움직이는 잔물결을 겹쳐 표현
                        float broadWave =
                            sinf(x * 0.92f + t * 1.15f) *
                            cosf(z * 0.86f - t * 0.92f);
                        float fineWave =
                            sinf((x + z) * 2.15f - t * 1.65f) *
                            cosf((x - z) * 1.75f + t * 1.20f);

                        float wave = broadWave * 0.65f + fineWave * 0.35f;
                        float shimmer = 0.5f + 0.5f * wave;

                        // 밝은 물결 띠가 나타나도록 파동의 고점과 저점 대비를 강화
                        float crest = fmaxf(0.0f, (sinf(wave * 5.0f + t * 0.65f) - 0.05f));
                        float alpha = (0.10f + shimmer * 0.16f + crest * 0.17f)
                            * 0.48f;

                        // 바닥 전체를 하얗게 만들지 않고 청록색 물빛만 선명하게 더한다.
                        float tint = 0.5f + 0.5f * sinf(wave * 3.0f - t * 0.55f);
                        glColor4f(0.34f + tint * 0.16f,
                            0.76f + tint * 0.20f,
                            0.86f + tint * 0.14f,
                            alpha);

                        glVertex3f(x, floorY + 0.042f, z);
                    }
                }
                glEnd();
            }
        }
    }

    glPopAttrib();
}

// ------------------------------------------------------------
// 천장 구조와 위쪽 균열에서 들어오는 수중 광선
// ------------------------------------------------------------
void drawCeilingAndBeams(float floorY)
{
    int rows = getRows(), cols = getCols();
    float width = cols * CELL, depth = rows * CELL;
    float ceilingY = floorY + wallHeight() + 0.05f;

    // 천장은 어두운 선체 철판과 녹슨 보강대만 남긴다.
    const float stairOpeningX = (STAIR_COL - 2) * CELL;
    const float stairOpeningZ = STAIR_ROW * CELL;
    const float stairEndZ = stairOpeningZ + STAIR_WIDTH;
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
    glDisable(GL_COLOR_MATERIAL);
    glDisable(GL_TEXTURE_2D);
    const GLfloat panelFill[] = { 0.082f, 0.078f, 0.075f, 1.f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, panelFill);
    setMaterial(0.23f, 0.22f, 0.21f, 24.f);
    const float underside = ceilingY - 0.02f;
    // Short faces give the vertex-lit flashlight enough samples across each panel.
    auto ceilingPanel = [&](float x0, float z0, float x1, float z1) {
        drawWallPanel(x0, x1, underside, underside + 0.12f, z0, z1, 0.f, false);
        glBegin(GL_QUADS);
        glNormal3f(0.f, -1.f, 0.f);
        for (float z = z0; z < z1; z += CELL) {
            const float nextZ = fminf(z + CELL, z1);
            for (float x = x0; x < x1; x += CELL) {
                const float nextX = fminf(x + CELL, x1);
                glVertex3f(x, underside, z);
                glVertex3f(nextX, underside, z);
                glVertex3f(nextX, underside, nextZ);
                glVertex3f(x, underside, nextZ);
            }
        }
        glEnd();
        };
    if (currentFloor == 1) {
        ceilingPanel(0, 0, width, stairOpeningZ);
        ceilingPanel(0, stairOpeningZ, stairOpeningX, stairEndZ);
        ceilingPanel(0, stairEndZ, width, depth);
    }
    else {
        ceilingPanel(0, 0, width, depth);
    }
    const GLfloat beamFill[] = { 0.045f, 0.043f, 0.042f, 1.f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, beamFill);
    for (int r = 1; r < rows; r += 3) {
        const float beamWidth = currentFloor == 1 && (r >= STAIR_ROW && r <= STAIR_ROW + STAIR_ROWS)
            ? stairOpeningX : width;
        drawCube(beamWidth * 0.5f, ceilingY - 0.05f, r * CELL,
            beamWidth, 0.12f, 0.18f, 0.16f, 0.15f, 0.145f);
    }
    for (int c = 2; c < cols; c += 4) {
        const bool crossesOpening = currentFloor == 1 && c * CELL >= stairOpeningX;
        const float firstEnd = crossesOpening ? stairOpeningZ : depth;
        drawCube(c * CELL, ceilingY - 0.05f, firstEnd * 0.5f,
            0.16f, 0.12f, firstEnd, 0.16f, 0.15f, 0.145f);
        if (crossesOpening) {
            drawCube(c * CELL, ceilingY - 0.05f, (depth + stairEndZ) * 0.5f,
                0.16f, 0.12f, depth - stairEndZ, 0.16f, 0.15f, 0.145f);
        }
    }
    glPopAttrib();
}

// ------------------------------------------------------------
// 계단과 2층 진입 지점
// ------------------------------------------------------------
void drawStaircase(float x, float y, float z, bool unlocked)
{
    // 선실 바닥에서 외부 상부 갑판으로 이어지는 계단.
    // 발판 아래는 주변 선체 벽과 같은 색의 계단형 막음벽으로 채워
    // 검은 틈이나 떠 있는 계단처럼 보이지 않게 한다.
    const int stepCount = STAIR_STEP_COUNT;
    const float rise = FLOOR2_Y / (float)stepCount;
    const float run = STAIR_RUN;
    const float treadDepth = 0.48f;
    const float treadWidth = STAIR_WIDTH;
    const float startX = x + STAIR_START_OFFSET;
    const float centerZ = z;

    const float metalR = unlocked ? 0.30f : 0.19f;
    const float metalG = unlocked ? 0.70f : 0.29f;
    const float metalB = unlocked ? 0.82f : 0.34f;

    // 계단 아래쪽을 일반 벽과 같은 어두운 청회색의 솔리드 구조로 채운다.
    // 각 단 아래에 쌓이는 블록이 계단형 외벽을 만들어 빈 공간을 가린다.
    for (int i = 0; i < stepCount; ++i) {
        const float top = rise * (float)i;
        const float stepX = startX + run * (float)i;
        if (top > 0.015f) {
            drawCube(stepX, y + top * 0.5f, centerZ,
                treadDepth + 0.025f, top, treadWidth + 0.04f,
                0.075f, 0.105f, 0.115f);
        }
    }

    // 진입부 바닥 발판
    drawCube(startX - 0.48f, y + 0.08f, centerZ,
        0.90f, 0.16f, treadWidth + 0.12f,
        0.16f, 0.24f, 0.27f);

    // 개별 금속 디딤판과 밝은 앞쪽 노징
    for (int i = 0; i < stepCount; ++i) {
        const float top = rise * (float)(i + 1);
        const float stepX = startX + run * (float)i;
        drawCube(stepX, y + top - rise * 0.5f, centerZ,
            treadDepth, rise, treadWidth, metalR, metalG, metalB);

        drawCube(stepX + treadDepth * 0.5f - 0.025f,
            y + top - 0.025f, centerZ,
            0.055f, 0.045f, treadWidth * 0.98f,
            0.48f, 0.72f, 0.76f);
    }

    const float topX = startX + run * (float)(stepCount - 1) + 0.62f;
    drawCube(topX, y + FLOOR2_Y - 0.10f, centerZ,
        1.55f, 0.20f, treadWidth + 0.18f,
        0.20f, 0.34f, 0.38f);

    // 양쪽 난간
    for (int side = -1; side <= 1; side += 2) {
        const float railZ = centerZ + side * (treadWidth * 0.5f + 0.06f);
        const float x1 = startX - 0.12f;
        const float x2 = topX + 0.62f;
        const float y1 = y + 0.78f;
        const float y2 = y + FLOOR2_Y + 0.78f;
        glLineWidth(4.0f);
        glColor3f(0.30f, 0.48f, 0.52f);
        glBegin(GL_LINES);
        glVertex3f(x1, y1, railZ);
        glVertex3f(x2, y2, railZ);
        glEnd();
        glLineWidth(1.0f);
    }

    // 상단 외부 갑판에 자연스럽게 이어지는 출구 프레임
    drawCube(topX + 0.88f, y + FLOOR2_Y + 0.95f, centerZ,
        0.16f, 1.90f, treadWidth + 0.30f,
        0.12f, 0.23f, 0.27f);
}

// ------------------------------------------------------------
// 보물 상태 및 미로 렌더링
// ------------------------------------------------------------
bool treasureCollected[3] = { false, false, false };
const int treasureRow[3] = { 5, 11, 25 };
const int treasureCol[3] = { 5, 4, 10 };

const int TREASURE_PARTICLE_COUNT = 72;
struct TreasureParticle {
    float x, y, z;
    float vx, vy, vz;
    float life, maxLife;
    float size;
    bool active;
};
TreasureParticle treasureParticles[TREASURE_PARTICLE_COUNT] = {};
float treasureBurstX = 0.0f, treasureBurstY = 0.0f, treasureBurstZ = 0.0f;
float treasureBurstStart = -1000.0f;

void spawnTreasureBurst(float x, float y, float z)
{
    treasureBurstX = x;
    treasureBurstY = y;
    treasureBurstZ = z;
    treasureBurstStart = getElapsedSeconds();

    for (int i = 0; i < TREASURE_PARTICLE_COUNT; ++i) {
        float a = (float)i * 2.39996323f;
        float spread = 0.45f + 0.55f * (float)((i * 17) % 23) / 22.0f;
        TreasureParticle& q = treasureParticles[i];
        q.x = x; q.y = y + 0.72f; q.z = z;
        q.vx = cosf(a) * spread * (0.45f + 0.15f * (i % 3));
        q.vz = sinf(a) * spread * (0.45f + 0.15f * (i % 4));
        q.vy = 0.55f + 0.10f * (i % 6);
        q.maxLife = q.life = 1.15f + 0.65f * (float)(i % 7) / 6.0f;
        q.size = 2.0f + (float)(i % 4);
        q.active = true;
    }
}

void updateTreasureParticles(float dt)
{
    for (int i = 0; i < TREASURE_PARTICLE_COUNT; ++i) {
        TreasureParticle& q = treasureParticles[i];
        if (!q.active) continue;
        q.life -= dt;
        if (q.life <= 0.0f) { q.active = false; continue; }
        q.x += q.vx * dt;
        q.y += q.vy * dt;
        q.z += q.vz * dt;
        q.vy -= 0.42f * dt;
        q.vx *= (1.0f - 0.35f * dt);
        q.vz *= (1.0f - 0.35f * dt);
    }
}

void drawTreasureEffects()
{
    bool any = false;
    for (int i = 0; i < TREASURE_PARTICLE_COUNT; ++i)
        if (treasureParticles[i].active) { any = true; break; }
    if (!any && getElapsedSeconds() - treasureBurstStart > 1.2f) return;

    GLboolean lightingWasOn = glIsEnabled(GL_LIGHTING);
    GLboolean fogWasOn = glIsEnabled(GL_FOG);
    GLboolean depthWasOn = glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);

    // 획득 직후 보물 위치에 짧게 퍼지는 금빛 후광
    float age = getElapsedSeconds() - treasureBurstStart;
    if (age >= 0.0f && age < 1.0f) {
        float alpha = 0.42f * (1.0f - age);
        float radius = 0.22f + age * 1.15f;
        glPushMatrix();
        glTranslatef(treasureBurstX, treasureBurstY + 0.72f, treasureBurstZ);
        glColor4f(1.0f, 0.68f, 0.16f, alpha);
        glutSolidSphere(radius, 18, 14);
        glPopMatrix();
    }

    glPointSize(4.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < TREASURE_PARTICLE_COUNT; ++i) {
        const TreasureParticle& q = treasureParticles[i];
        if (!q.active) continue;
        float fade = q.life / q.maxLife;
        float pulse = 0.75f + 0.25f * sinf(getElapsedSeconds() * 12.0f + i);
        glColor4f(1.0f, 0.66f + 0.25f * pulse, 0.12f, fade * pulse);
        glVertex3f(q.x, q.y, q.z);
    }
    glEnd();

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    if (depthWasOn) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (fogWasOn) glEnable(GL_FOG); else glDisable(GL_FOG);
    if (lightingWasOn) glEnable(GL_LIGHTING); else glDisable(GL_LIGHTING);
}

bool hasUncollectedTreasure(int row, int col)
{
    for (int i = 0; i < TOTAL_TREASURES; ++i) {
        if (treasureRow[i] == row && treasureCol[i] == col && !treasureCollected[i]) {
            return true;
        }
    }
    return false;
}

void drawRescueSubmarine(float x, float floorY, float z, bool airborne = false)
{
    const float t = getElapsedSeconds();
    const float beaconPulse = 0.72f + 0.28f * sinf(t * 3.2f);
    // 탑승 후 상승 단계에서는 추진기가 더 빠르게 회전한다.
    const float propellerAngle = t * (airborne ? 1250.0f : 520.0f);

    // The ocean uses vertex colors and the island uses emissive materials.
    // Draw the hull with its own opaque materials in both views.
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT);
    glEnable(GL_LIGHTING);
    glDisable(GL_COLOR_MATERIAL);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    const GLfloat noEmission[] = { 0.0f, 0.0f, 0.0f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, noEmission);
    if (airborne) {
        // Keep a neutral fill and directional light throughout the ascent shot.
        const GLfloat fill[] = { 0.42f, 0.42f, 0.42f, 1.0f };
        const GLfloat key[] = { 0.72f, 0.72f, 0.72f, 1.0f };
        const GLfloat direction[] = { -0.5f, 0.9f, 0.65f, 0.0f };
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, fill);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, key);
        glLightfv(GL_LIGHT0, GL_POSITION, direction);
        glDisable(GL_LIGHT1);
    }

    glPushMatrix();
    glTranslatef(x + CELL * 0.5f, floorY + 0.58f, z + CELL * 0.5f);
    glRotatef(180.f, 0.f, 1.f, 0.f); // Stern faces the approach from the north.

    // 주 선체
    glPushMatrix();
    glScalef(0.72f, 0.43f, 0.88f);
    setMaterial(0.20f, 0.31f, 0.34f, 52.0f);
    glutSolidSphere(1.0, 28, 20);
    glPopMatrix();

    // 앞쪽 둥근 노즈
    glPushMatrix();
    glTranslatef(0.0f, 0.015f, -0.68f);
    glScalef(0.48f, 0.34f, 0.34f);
    setMaterial(0.29f, 0.43f, 0.45f, 45.0f);
    glutSolidSphere(1.0, 24, 18);
    glPopMatrix();

    // 조종석 유리 돔과 테두리
    glPushMatrix();
    glTranslatef(0.0f, 0.34f, -0.22f);
    glScalef(0.34f, 0.24f, 0.39f);
    setMaterial(0.22f, 0.72f, 0.78f, 90.0f);
    glutSolidSphere(1.0, 24, 18);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.0f, 0.32f, -0.22f);
    glScalef(0.37f, 0.265f, 0.42f);
    setMaterial(0.055f, 0.10f, 0.12f, 70.0f);
    glutWireSphere(1.0, 18, 12);
    glPopMatrix();

    // 좌우 안정 날개와 뒤쪽 수직 핀
    drawCube(-0.67f, -0.02f, 0.43f, 0.42f, 0.075f, 0.48f,
        0.15f, 0.25f, 0.28f);
    drawCube(0.67f, -0.02f, 0.43f, 0.42f, 0.075f, 0.48f,
        0.15f, 0.25f, 0.28f);
    drawCube(0.0f, 0.40f, 0.48f, 0.10f, 0.40f, 0.42f,
        0.17f, 0.28f, 0.31f);

    // 선체 양쪽 관측창
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 2; ++i) {
            glPushMatrix();
            glTranslatef(side * 0.705f, 0.10f, -0.10f + i * 0.43f);
            glScalef(0.045f, 0.105f, 0.105f);
            setMaterial(0.20f, 0.78f, 0.86f, 85.0f);
            glutSolidSphere(1.0, 14, 10);
            glPopMatrix();
        }
    }

    // 전면 탐조등 2개
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        glTranslatef(side * 0.27f, -0.12f, -0.91f);
        glScalef(0.095f, 0.075f, 0.055f);
        setMaterial(0.55f, 0.92f, 1.0f, 95.0f);
        glutSolidSphere(1.0, 14, 10);
        glPopMatrix();
    }

    // 후면 추진기 링과 회전 프로펠러
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 0.88f);
    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    setMaterial(0.12f, 0.20f, 0.23f, 65.0f);
    glutSolidTorus(0.045, 0.19, 10, 20);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 0.91f);
    glRotatef(propellerAngle, 0.0f, 0.0f, 1.0f);
    setMaterial(0.48f, 0.61f, 0.63f, 55.0f);
    for (int blade = 0; blade < 3; ++blade) {
        glPushMatrix();
        glRotatef(blade * 120.0f, 0.0f, 0.0f, 1.0f);
        drawCube(0.0f, 0.16f, 0.0f, 0.075f, 0.34f, 0.045f,
            0.48f, 0.61f, 0.63f);
        glPopMatrix();
    }
    glPopMatrix();

    // 점멸하는 구조 신호등
    glPushMatrix();
    glTranslatef(-0.48f, 0.39f, 0.32f);
    glScalef(0.075f, 0.075f, 0.075f);
    setMaterial(0.95f, 0.12f * beaconPulse, 0.08f, 100.0f);
    glutSolidSphere(1.0, 12, 10);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.48f, 0.39f, 0.32f);
    glScalef(0.075f, 0.075f, 0.075f);
    setMaterial(0.08f, 0.75f * beaconPulse, 0.95f, 100.0f);
    glutSolidSphere(1.0, 12, 10);
    glPopMatrix();

    // 바닥 받침대는 정박 중에만 표시한다.
    if (!airborne) {
        drawCube(0.0f, -0.48f, 0.05f, 1.38f, 0.10f, 1.42f,
            0.09f, 0.15f, 0.17f);
    }
    glPopMatrix();
    glPopAttrib();
}

// 잠수정 후방 추진기에서 발생해 위로 떠오르는 기포 효과
void drawSubmarineBubbles(float centerX, float centerY, float centerZ)
{
    const float t = getElapsedSeconds();
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < 22; ++i) {
        const float phase = fmodf(t * (0.72f + 0.035f * (i % 6)) + i * 0.37f, 2.8f);
        const float spread = sinf(t * 2.1f + i * 1.7f) * (0.12f + phase * 0.10f);
        const float bx = centerX + spread + ((i % 3) - 1) * 0.10f;
        const float by = centerY - 0.05f + phase * 0.62f;
        const float bz = centerZ - 1.05f - phase * 0.34f;
        const float radius = 0.035f + (i % 4) * 0.012f;
        const float alpha = 0.30f + 0.18f * (1.0f - phase / 2.8f);
        glColor4f(0.55f, 0.88f, 1.0f, alpha);
        glPushMatrix();
        glTranslatef(bx, by, bz);
        glutSolidSphere(radius, 9, 7);
        glPopMatrix();
    }
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

// 상승 연출용: 수면의 푸른 빛, 잔물결, 아래로 비치는 빛줄기를 표현한다.
// 수면은 잠수정 위쪽에 배치하고 반투명하게 그려 미로와 잠수정이 함께 보이게 한다.
void drawOceanSurface(float centerX, float surfaceY, float centerZ, float halfSize, float progress)
{
    const float t = getElapsedSeconds();
    const float alpha = 0.16f + 0.10f * progress;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    // 넓은 청록색 수면 면
    glColor4f(0.10f, 0.48f, 0.60f, alpha);
    glBegin(GL_QUADS);
    glVertex3f(centerX - halfSize, surfaceY, centerZ - halfSize);
    glVertex3f(centerX + halfSize, surfaceY, centerZ - halfSize);
    glVertex3f(centerX + halfSize, surfaceY, centerZ + halfSize);
    glVertex3f(centerX - halfSize, surfaceY, centerZ + halfSize);
    glEnd();

    // 수면의 잔물결을 표현하는 얇은 청록색 선
    glLineWidth(1.4f);
    for (int i = -7; i <= 7; ++i) {
        float z = centerZ + i * 1.55f;
        glColor4f(0.48f, 0.88f, 0.96f, 0.12f + 0.08f * (0.5f + 0.5f * sinf(t * 2.0f + i)));
        glBegin(GL_LINE_STRIP);
        for (int j = 0; j <= 24; ++j) {
            float x = centerX - halfSize + (2.0f * halfSize * j / 24.0f);
            float wave = 0.10f * sinf(x * 0.55f + t * 1.8f + i) +
                0.045f * sinf(x * 1.1f - t * 1.3f);
            glVertex3f(x, surfaceY + wave, z + 0.12f * sinf(x * 0.35f + t + i));
        }
        glEnd();
    }

    // 수면에서 아래로 내려오는 넓고 희미한 빛기둥
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 6; ++i) {
        float x = centerX - 8.0f + i * 3.2f + 0.45f * sinf(t * 0.35f + i);
        float z = centerZ - 7.0f + (i % 3) * 5.0f;
        float w = 0.55f + 0.18f * sinf(t + i);
        glColor4f(0.42f, 0.78f, 0.92f, 0.045f);
        glVertex3f(x - w, surfaceY - 0.15f, z);
        glVertex3f(x + w, surfaceY - 0.15f, z);
        glColor4f(0.42f, 0.78f, 0.92f, 0.0f);
        glVertex3f(x + 1.8f, surfaceY - 8.0f, z + 1.8f);
    }
    glEnd();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

// 수면을 통과한 뒤 보이는 밝은 바깥 하늘의 햇빛
void drawOpenSkySun(float x, float y, float z, float intensity)
{
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 햇빛 주변의 부드러운 후광
    glColor4f(1.0f, 0.91f, 0.66f, 0.10f * intensity);
    glPushMatrix();
    glTranslatef(x, y, z);
    glutSolidSphere(3.8f, 24, 16);
    glPopMatrix();

    // 밝은 태양 원반
    glColor4f(1.0f, 0.96f, 0.80f, 0.92f * intensity);
    glPushMatrix();
    glTranslatef(x, y, z - 0.08f);
    glutSolidSphere(1.45f, 24, 16);
    glPopMatrix();

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}


// 열대섬의 야자수: 휘어진 줄기와 여러 방향으로 뻗은 잎을 저폴리 형태로 표현한다.
void drawTropicalPalm(float x, float baseY, float z, float scale, float lean)
{
    glPushMatrix();
    glTranslatef(x, baseY, z);
    glScalef(scale, scale, scale);

    // 야자수 줄기(약간 기울어진 갈색 줄기)
    glPushMatrix();
    glTranslatef(lean * 0.42f, 1.15f, 0.0f);
    glRotatef(-lean * 13.0f, 0.0f, 0.0f, 1.0f);
    glScalef(0.19f, 1.48f, 0.19f);
    setMaterial(0.58f, 0.34f, 0.13f, 5.0f);
    glutSolidSphere(1.0f, 10, 8);
    glPopMatrix();

    // 꼭대기 잎자루와 8개의 길쭉한 야자잎
    const float crownX = lean * 0.82f;
    const float crownY = 2.35f;
    for (int i = 0; i < 10; ++i) {
        const float a = (2.0f * PI * i) / 10.0f;
        const float dx = cosf(a);
        const float dz = sinf(a);
        glPushMatrix();
        glTranslatef(crownX + dx * 0.70f, crownY - 0.08f, dz * 0.70f);
        glRotatef(-a * 180.0f / PI, 0.0f, 1.0f, 0.0f);
        glRotatef(-24.0f, 0.0f, 0.0f, 1.0f);
        glScalef(1.42f, 0.13f, 0.30f);
        if (i % 3 == 0) setIslandMaterial(0.12f, 0.48f, 0.10f, 0.035f, 0.15f, 0.025f, 8.0f);
        else if (i % 3 == 1) setIslandMaterial(0.18f, 0.58f, 0.12f, 0.045f, 0.18f, 0.030f, 8.0f);
        else setIslandMaterial(0.08f, 0.38f, 0.08f, 0.025f, 0.11f, 0.020f, 8.0f);
        glutSolidSphere(1.0f, 12, 8);
        glPopMatrix();
    }
    // 야자 열매
    glPushMatrix();
    glTranslatef(crownX, crownY - 0.03f, 0.0f);
    setMaterial(0.48f, 0.29f, 0.10f, 4.0f);
    glutSolidSphere(0.20f, 10, 8);
    glPopMatrix();
    glPopMatrix();
}

// 수면 위 탈출 장면: 여러 열대섬과 야자수, 햇빛이 있는 밝은 바다를 표현한다.
void drawOpenOceanIslandScene(float cx, float surfaceY, float cz, float intensity)
{
    const float t = getElapsedSeconds();
    if (intensity < 0.01f) return;

    glDisable(GL_FOG);
    glEnable(GL_DEPTH_TEST);

    // 바다 표면의 넓은 청록색 바탕
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    glColor4f(0.055f, 0.52f, 0.68f, 0.99f * intensity);
    glBegin(GL_QUADS);
    glVertex3f(cx - 220.0f, surfaceY - 0.12f, cz - 220.0f);
    glVertex3f(cx + 220.0f, surfaceY - 0.12f, cz - 220.0f);
    glVertex3f(cx + 220.0f, surfaceY - 0.12f, cz + 220.0f);
    glVertex3f(cx - 220.0f, surfaceY - 0.12f, cz + 220.0f);
    glEnd();

    // 햇빛을 반사하는 잔물결
    glLineWidth(1.4f);
    for (int row = -16; row <= 16; ++row) {
        const float z = cz - 42.0f + row * 2.65f;
        const float shimmer = 0.5f + 0.5f * sinf(t * 1.7f + row * 0.7f);
        glColor4f(0.65f, 0.91f, 1.0f, (0.18f + 0.20f * shimmer) * intensity);
        glBegin(GL_LINE_STRIP);
        for (int j = 0; j <= 44; ++j) {
            const float x = cx - 58.0f + j * (116.0f / 44.0f);
            const float wave = 0.045f * sinf(x * 0.42f + t * 1.8f + row);
            glVertex3f(x, surfaceY + wave, z + 0.20f * sinf(x * 0.19f + t + row));
        }
        glEnd();
    }
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);

    // 섬 하나와 그 위의 야자수들을 함께 배치한다.
    auto tropicalIsland = [&](float x, float z, float sx, float sy, float sz, int palms) {
        // 모래 해안 띠
        glPushMatrix();
        glTranslatef(x, surfaceY + 0.10f, z);
        glScalef(sx * 1.10f, 0.20f, sz * 1.10f);
        setIslandMaterial(0.62f, 0.52f, 0.30f, 0.035f, 0.028f, 0.010f, 7.0f);
        glutSolidSphere(1.0f, 24, 12);
        glPopMatrix();

        // 중앙의 초록 언덕
        glPushMatrix();
        glTranslatef(x, surfaceY + sy * 0.30f, z);
        glScalef(sx, sy, sz);
        setIslandMaterial(0.16f, 0.48f, 0.12f, 0.045f, 0.13f, 0.025f, 10.0f);
        glutSolidSphere(1.0f, 24, 14);
        glPopMatrix();

        // 야자수를 섬 위에 서로 다른 높이와 기울기로 배치
        for (int k = 0; k < palms; ++k) {
            const float offsetX = (k - (palms - 1) * 0.5f) * sx * 0.30f;
            const float offsetZ = ((k % 2) ? 0.24f : -0.22f) * sz;
            const float palmScale = 1.05f + 0.12f * (k % 3);
            drawTropicalPalm(x + offsetX, surfaceY + sy * 0.72f,
                z + offsetZ, palmScale, (k % 2) ? 0.55f : -0.45f);
        }
        };

    // 상승 카메라 앞에 가까운 섬 두 개와 먼 섬 두 개를 엇갈려 배치한다.
    tropicalIsland(cx + 18.0f, cz + 12.0f, 4.9f, 2.5f, 3.6f, 4);
    tropicalIsland(cx - 6.5f, cz + 25.5f, 5.2f, 2.9f, 3.6f, 4);
    tropicalIsland(cx + 30.0f, cz + 48.0f, 4.8f, 3.0f, 3.8f, 3);
    tropicalIsland(cx + 6.5f, cz + 42.0f, 3.5f, 1.8f, 2.8f, 2);

    // 햇빛 원반과 따뜻한 후광
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 0.88f, 0.52f, 0.16f * intensity);
    glPushMatrix();
    glTranslatef(cx + 14.0f, surfaceY + 27.0f, cz - 34.0f);
    glutSolidSphere(8.5f, 32, 20);
    glPopMatrix();
    glColor4f(1.0f, 0.97f, 0.82f, 0.98f * intensity);
    glPushMatrix();
    glTranslatef(cx + 14.0f, surfaceY + 27.0f, cz - 34.0f);
    glutSolidSphere(2.2f, 28, 18);
    glPopMatrix();

    // 밝은 흰 구름
    for (int c = 0; c < 5; ++c) {
        glColor4f(0.96f, 0.99f, 1.0f, 0.72f * intensity);
        glPushMatrix();
        glTranslatef(cx - 27.0f + c * 7.0f, surfaceY + 30.0f + (c % 2) * 1.7f,
            cz - 40.0f - (c % 3) * 2.0f);
        glScalef(3.8f, 0.85f, 1.7f);
        glutSolidSphere(1.0f, 18, 12);
        glPopMatrix();
    }
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

// 잠수정이 수면을 뚫고 나올 때 퍼지는 원형 물보라
void drawSurfaceSplash(float x, float surfaceY, float z, float progress)
{
    if (progress < 0.0f || progress > 1.0f) return;
    const float pulse = 0.5f + 0.5f * sinf(getElapsedSeconds() * 8.0f);
    const float radius = 0.8f + progress * 4.2f + pulse * 0.22f;

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColor4f(0.62f, 0.91f, 1.0f, 0.48f * (1.0f - progress * 0.45f));
    glLineWidth(3.0f);
    for (int ring = 0; ring < 3; ++ring) {
        glBegin(GL_LINE_LOOP);
        const float r = radius + ring * 0.42f;
        for (int i = 0; i < 64; ++i) {
            const float a = (float)i * 6.2831853f / 64.0f;
            const float wobble = 1.0f + 0.035f * sinf(a * 7.0f + getElapsedSeconds() * 4.0f);
            glVertex3f(x + cosf(a) * r * wobble, surfaceY + 0.04f * ring,
                z + sinf(a) * r * wobble);
        }
        glEnd();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

namespace deckHull {
    std::wstring wide(const std::string& value) {
        if (value.empty()) return {};
        int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), (int)value.size(), nullptr, 0);
        UINT cp = len ? CP_UTF8 : CP_ACP;
        len = MultiByteToWideChar(cp, 0, value.data(), (int)value.size(), nullptr, 0);
        std::wstring result(len, L' ');
        if (len) MultiByteToWideChar(cp, 0, value.data(), (int)value.size(), &result[0], len);
        return result;
    }
    std::string restOfLine(std::istream& input) {
        std::string text;
        std::getline(input >> std::ws, text);
        size_t end = text.find_last_not_of(" \r\t");
        if (end == std::string::npos) return {};
        text.resize(end + 1);
        if (text.size() >= 2 && text.front() == '"' && text.back() == '"') return text.substr(1, text.size() - 2);
        return text;
    }
    bool loadHullPhoto(const std::wstring& path, GLuint& texture) {
        static std::map<std::wstring, GLuint> textures;
        wchar_t full[MAX_PATH];
        DWORD n = GetFullPathNameW(path.c_str(), MAX_PATH, full, nullptr);
        const std::wstring key = n && n < MAX_PATH ? full : path;
        auto found = textures.find(key);
        if (found != textures.end()) { texture = found->second; return true; }
        if (!uploadTexture(path, texture, true)) return false;
        textures.emplace(key, texture);
        return true;
    }
    void loadMaterials(const std::wstring& path, int floor) {
        std::ifstream in(path.c_str());
        if (!in) { std::fprintf(stderr, "Missing MTL: %ls\n", path.c_str()); return; }
        const auto dir = path.substr(0, path.find_last_of(L"/\\") + 1);
        std::string line, type;
        while (std::getline(in, line)) {
            std::istringstream fields(line); if (!(fields >> type)) continue;
            if (type == "newmtl") {
                wallPhoto::materials.emplace_back();
                fields >> wallPhoto::materials.back().name;
            }
            else if (!wallPhoto::materials.empty()) {
                auto& m = wallPhoto::materials.back();
                if (type == "Kd") fields >> m.kd[0] >> m.kd[1] >> m.kd[2];
                if (type == "map_Kd") m.map = restOfLine(fields);
            }
        }
        ULONG_PTR token = 0;
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return;
        size_t photoIndex = 0;
        for (auto& m : wallPhoto::materials) {
            updateHullProgress(floor, "Hull textures", 0.02f + 0.36f * float(photoIndex++) / wallPhoto::materials.size());
            if (!m.map.empty()) {
                const auto map = wide(m.map);
                if (!loadHullPhoto(dir + map, m.texture) && !loadHullPhoto(map, m.texture))
                    loadHullPhoto(dir + map.substr(map.find_last_of(L"/\\") + 1), m.texture);
            }
            else {
                for (const auto* ext : { L".jpg", L".png", L".jpeg" })
                    if (loadHullPhoto(dir + wide(m.name) + ext, m.texture)) break;
                const char* guess = wallPhoto::previewPhoto(m.name);
                if (!m.texture && guess) loadHullPhoto(dir + wide(guess), m.texture);
            }
            if (!m.texture) std::fprintf(stderr, "No photo loaded for %s\n", m.name.c_str());
        }
        Gdiplus::GdiplusShutdown(token);
    }

    // Runs follow the gaps between partitions along the four sides of each deck.
    // Coordinates here are in Maya grid units. Keep a whole run together when
    // fitting its ends, so neighbouring parts of each assembly stay registered.
    enum Side { West, East, North, South };
    struct Bounds {
        float lo[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
        float hi[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        void add(const float* p) {
            for (int k = 0; k < 3; ++k) {
                lo[k] = fminf(lo[k], p[k]);
                hi[k] = fmaxf(hi[k], p[k]);
            }
        }
    };
    struct Run {
        Side side;
        float start, end;
        float minAlong = FLT_MAX, maxAlong = -FLT_MAX, back = FLT_MAX;
        GLuint mesh = 0;
        Bounds bounds;
        std::vector<Bounds> solids;
        Run(Side edge, float first, float last) : side(edge), start(first), end(last) {}
    };
    std::vector<Run> decks[2] = { {
        { West,4,6 },{ West,7,14 },{ West,15,21 },{ West,22,27 },
        { East,4,12 },{ East,13,21 },{ East,22,26 },
        { North,3,8 },{ North,9,14 },{ South,1,12 }
    },{
        { West,1,14 },{ East,1,2.8f },{ East,3,9 },{ East,12,14 },
        { North,4,14 },{ South,1,14 }
    } };

    // The Maya export contains bolted rings as separate parts. Measure the bore
    // before the side-specific fit, then use that same fit for the opening and light.
    float boreFraction(const std::vector<SOR_Triangle>& mesh, size_t first, size_t last,
        const Bounds& box, int along)
    {
        const float width = box.hi[along] - box.lo[along];
        const float height = box.hi[1] - box.lo[1];
        const float depth = box.hi[2 - along] - box.lo[2 - along];
        if (width < 0.9f || width > 1.15f || fabsf(width - height) > 0.025f || depth > 0.2f)
            return 0.f;
        const float mid = (box.lo[along] + box.hi[along]) * 0.5f;
        const float cy = (box.lo[1] + box.hi[1]) * 0.5f;
        float innerSq = 1.f;
        for (size_t i = first; i < last; ++i) {
            for (const auto& v : mesh[i].v) {
                const float u = 2.f * (v[along] - mid) / width, y = 2.f * (v[1] - cy) / height;
                const float rr = u * u + y * y;
                if (rr < 0.55f * 0.55f || rr > 1.02f * 1.02f) return 0.f;
                innerSq = fminf(innerSq, rr);
            }
        }
        return sqrtf(innerSq);
    }

    struct Opening {
        Side side;
        float along, y, radius, ry, front, innerFace, sign;
        float reach = -1.f;
        // front and innerFace are world X on the east/west walls, world Z elsewhere.
    };
    struct CutTile { std::vector<size_t> windows; GLuint mesh = 0; };
    std::vector<Opening> windows[2];
    CutTile cutTiles[2][FLOOR1_ROWS][FLOOR1_COLS];

    void addOpening(int floor, Side side, const Bounds& b, float fraction)
    {
        const int a = side < North ? 2 : 0, d = 2 - a;
        const int rows = floor == 1 ? FLOOR1_ROWS : FLOOR2_ROWS;
        const float sign = (side == West || side == North) ? 1.f : -1.f;
        const float face = side == East ? (FLOOR2_COLS - 1) * CELL : side == South ? (rows - 1) * CELL : CELL;
        Opening p{ side, (b.lo[a] + b.hi[a]) * 0.5f, (b.lo[1] + b.hi[1]) * 0.5f,
                  (b.hi[a] - b.lo[a]) * 0.5f * fraction, (b.hi[1] - b.lo[1]) * 0.5f * fraction,
                  sign > 0 ? b.hi[d] : b.lo[d], face, sign };
        auto& ports = windows[floor - 1];
        for (const auto& old : ports)
            if (old.side == side && fabsf(old.along - p.along) < 0.01f && fabsf(old.y - p.y) < 0.01f)
                return;
        const size_t id = ports.size();
        ports.push_back(p);
        for (int k = int((p.along - p.radius) / CELL); k <= int((p.along + p.radius) / CELL); ++k) {
            const int row = side < North ? k : side == North ? 0 : rows - 1;
            const int col = side < North ? (side == West ? 0 : FLOOR1_COLS - 1) : k;
            if (row >= 0 && row < rows && col >= 0 && col < FLOOR1_COLS)
                cutTiles[floor - 1][row][col].windows.push_back(id);
        }
    }

    void portVertex(const Opening& p, float u, float y, float depth) {
        if (p.side < North) glVertex3f(depth, y, u);
        else glVertex3f(u, y, depth);
    }

    // Cut both sides of the perimeter block. Interpolate the Maya ring polygon
    // at tile boundaries so a split window stays open across the shared seam.
    bool drawPiercedTile(float x, float z, float floorY)
    {
        auto& tile = cutTiles[currentFloor - 1][int(z / CELL)][int(x / CELL)];
        if (tile.windows.empty()) return false;
        if (tile.mesh) { glCallList(tile.mesh); return true; }
        const auto& ports = windows[currentFloor - 1];
        std::sort(tile.windows.begin(), tile.windows.end(), [&](size_t a, size_t b) {
            return ports[a].along < ports[b].along;
            });
        tile.mesh = glGenLists(1);
        if (tile.mesh) glNewList(tile.mesh, GL_COMPILE_AND_EXECUTE);
        const Opening& first = ports[tile.windows.front()];
        const bool sideWall = first.side < North;
        const int row = int(z / CELL), col = int(x / CELL);
        // Keep the caps, and keep exposed tile ends such as those near the stairs.
        unsigned faces = (1u << 4) | (1u << 5);
        auto solid = [&](int r, int c) {return r >= 0 && r < getRows() && c >= 0 && c < getCols() && getMazeRow(r)[c] == '#';};
        if (!solid(row - (sideWall ? 1 : 0), col - (sideWall ? 0 : 1))) faces |= 1u << (sideWall ? 0 : 2);
        if (!solid(row + (sideWall ? 1 : 0), col + (sideWall ? 0 : 1))) faces |= 1u << (sideWall ? 1 : 3);
        const float h = wallHeight(), left = sideWall ? z : x, right = left + CELL;
        drawWallPanel(x, x + CELL, 0, h, z, z + CELL, floorY, true, faces);
        glBegin(GL_QUADS);
        for (int layer = 0;layer < 2;++layer) {
            const float normal = layer ? -first.sign : first.sign;
            const float plane = first.innerFace - layer * first.sign * CELL;
            glNormal3f(sideWall ? normal : 0.f, 0.f, sideWall ? 0.f : normal);
            auto vertex = [&](float u, float y) {
                glTexCoord2f((sideWall ? -normal : normal) * u / (2 * h), y / h);
                portVertex(first, u, y + floorY, plane);
                };
            auto strip = [&](float a, float b, float ya, float yb, float topA, float topB) {
                if (b <= a) return;
                vertex(a, ya);vertex(b, yb);vertex(b, topB);vertex(a, topA);
                };
            float cursor = left;
            for (size_t index : tile.windows) {
                const auto& p = ports[index];
                strip(cursor, fminf(right, p.along - p.radius), 0, 0, h, h);
                // The inner loop of the exported ring has 36 vertices.
                for (int k = 0;k < 18;++k) {
                    const float a0 = PI * k / 18, a1 = PI * (k + 1) / 18;
                    const float u0 = p.along - p.radius * cosf(a0), u1 = p.along - p.radius * cosf(a1);
                    float a = fmaxf(left, u0), b = fminf(right, u1);
                    if (b <= a) continue;
                    const float y0 = p.ry * sinf(a0), y1 = p.ry * sinf(a1);
                    const float ya = y0 + (y1 - y0) * (a - u0) / (u1 - u0), yb = y0 + (y1 - y0) * (b - u0) / (u1 - u0);
                    strip(a, b, 0, 0, p.y - ya, p.y - yb);
                    strip(a, b, p.y + ya, p.y + yb, h, h);
                }
                cursor = fmaxf(cursor, p.along + p.radius);
            }
            strip(cursor, right, 0, 0, h, h);
        }
        glEnd();
        if (tile.mesh) glEndList();
        return true;
    }

    Run& chooseRun(const Bounds& box, int floor) {
        auto& runs = decks[floor - 1];
        float x = (box.lo[0] + box.hi[0]) * 0.5f;
        float z = (box.lo[2] + box.hi[2]) * 0.5f;
        float distances[] = { x, FLOOR1_COLS - x, z, (floor == 1 ? FLOOR1_ROWS : FLOOR2_ROWS) - z };
        int edge = 0;
        for (int i = 1; i < 4; ++i)
            if (distances[i] < distances[edge]) edge = i;
        // The loose fittings at z=14.59 belong to the west assembly ending at 14.
        if (floor == 1 && edge == West && z >= 14.0f && z < 14.8f) return runs[1];
        const float along = edge < North ? z : x;
        Run* closest = &runs[0];
        float best = FLT_MAX;
        for (auto& run : runs) {
            if (run.side != edge) continue;
            float distance = fmaxf(run.start - along, fmaxf(0.f, along - run.end));
            if (distance < best) { best = distance; closest = &run; }
        }
        return *closest;
    }

    void fit(std::vector<SOR_Triangle>& triangles, const std::vector<size_t>& starts, int floor) {
        auto& runs = decks[floor - 1];
        const int rows = floor == 1 ? FLOOR1_ROWS : FLOOR2_ROWS;
        const float rotation = floor == 1 ? 1.f : -1.f;
        struct Part { size_t first, last; Run* run; float bore; };
        std::vector<Part> parts;
        for (size_t i = 1; i < starts.size(); ++i) {
            updateHullProgress(floor, "Aligning fixtures", 0.86f + 0.02f * float(i) / starts.size());
            Bounds box;
            for (size_t j = starts[i - 1]; j < starts[i]; ++j) {
                auto& tri = triangles[j];
                for (int k = 0; k < 3; ++k) {
                    float* v = tri.v[k];
                    float x = v[0];
                    v[0] = FLOOR1_COLS * 0.5f + rotation * v[2];
                    if (floor == 2) v[1] -= 2.f; // Upper Maya deck is modeled two grid units above zero.
                    v[2] = FLOOR1_ROWS * 0.5f - rotation * x;
                    float* n = tri.n[k];
                    const float nx = n[0];
                    n[0] = rotation * n[2]; n[2] = -rotation * nx;
                    box.add(v);
                }
            }
            Run& run = chooseRun(box, floor);
            int along = run.side < North ? 2 : 0;
            run.minAlong = fminf(run.minAlong, box.lo[along]);
            run.maxAlong = fmaxf(run.maxAlong, box.hi[along]);
            float back = run.side == East ? FLOOR1_COLS - box.hi[0] :
                run.side == South ? rows - box.hi[2] : box.lo[2 - along];
            run.back = fminf(run.back, back);
            const float bore = boreFraction(triangles, starts[i - 1], starts[i], box, along);
            parts.push_back({ starts[i - 1], starts[i], &run, bore });
        }

        for (auto& run : runs) {
            if (run.minAlong >= run.maxAlong) continue;
            updateHullProgress(floor, "Building hull", 0.88f + 0.07f * float(&run - runs.data()) / runs.size());
            const int along = run.side < North ? 2 : 0;
            const int across = 2 - along;
            const float from = fmaxf(run.minAlong, run.start + 0.008f);
            const float to = fminf(run.maxAlong, run.end - 0.008f);
            const float stretch = (to - from) / (run.maxAlong - run.minAlong);
            const float edge = run.side == East ? float(FLOOR1_COLS) :
                run.side == South ? float(rows) : 0.f;
            const float sign = edge == 0.f ? 1.f : -1.f;
            const float depthScale = floor == 1 ? 0.72f : (run.side == East ? 0.39f : 0.62f);
            const float heightScale = (floor == 1 ? FLOOR1_WALL_HEIGHT : FLOOR2_WALL_HEIGHT) / (2.02f * CELL);
            std::vector<std::vector<size_t>> buckets(wallPhoto::materials.size() + 1);
            for (const Part& part : parts) {
                if (part.run != &run) continue;
                Bounds box;
                for (size_t j = part.first; j < part.last; ++j) {
                    auto& tri = triangles[j];
                    buckets[tri.material + 1].push_back(j);
                    for (int k = 0; k < 3; ++k) {
                        float* p = tri.v[k];
                        p[along] = CELL * (from + (p[along] - run.minAlong) * stretch);
                        const float depth = sign * (p[across] - edge) - run.back;
                        p[across] = CELL * (edge + sign * (1.002f + depth * depthScale));
                        p[1] = CELL * (0.003f + p[1] * heightScale);
                        // Inverse transpose for the nonuniform fit; GL_NORMALIZE is enabled.
                        tri.n[k][along] /= stretch;
                        tri.n[k][across] /= depthScale;
                        tri.n[k][1] /= heightScale;
                        box.add(p);
                    }
                }
                if (part.bore > 0.f) addOpening(floor, run.side, box, part.bore);
                run.bounds.add(box.lo);
                run.bounds.add(box.hi);
                if (box.lo[1] < STANDING_EYE_HEIGHT + 0.15f && box.hi[1] > 0.10f)
                    run.solids.push_back(box);
            }

            run.mesh = glGenLists(1);
            if (!run.mesh) continue;
            glNewList(run.mesh, GL_COMPILE);
            for (size_t i = 0; i < buckets.size(); ++i) {
                if (buckets[i].empty()) continue;
                const auto* m = i ? &wallPhoto::materials[i - 1] : nullptr;
                if (m && m->texture) {
                    glEnable(GL_TEXTURE_2D);
                    glBindTexture(GL_TEXTURE_2D, m->texture);
                    setMaterial(0.97f, 0.97f, 0.97f, 20.f);
                }
                else {
                    glDisable(GL_TEXTURE_2D);
                    if (m) setMaterial(m->kd[0], m->kd[1], m->kd[2]);
                    else setMaterial(0.24f, 0.32f, 0.31f);
                }
                glBegin(GL_TRIANGLES);
                for (size_t j : buckets[i]) {
                    const auto& tri = triangles[j];
                    for (int k = 0; k < 3; ++k) {
                        glNormal3fv(tri.n[k]);
                        glTexCoord2fv(tri.uv[k]);
                        glVertex3fv(tri.v[k]);
                    }
                }
                glEnd();
            }
            glEndList();
        }
    }

    float distanceSquared(const Bounds& b, float x, float z) {
        const float dx = fmaxf(b.lo[0] - x, fmaxf(0.f, x - b.hi[0]));
        const float dz = fmaxf(b.lo[2] - z, fmaxf(0.f, z - b.hi[2]));
        return dx * dx + dz * dz;
    }

    bool blocks(float x, float z) {
        const auto& runs = decks[currentFloor - 1];
        const float limit = PLAYER_RADIUS * PLAYER_RADIUS;
        for (const auto& run : runs) {
            if (!run.mesh || distanceSquared(run.bounds, x, z) >= limit) continue;
            for (const auto& box : run.solids)
                if (distanceSquared(box, x, z) < limit) return true;
        }
        return false;
    }

    void draw(bool overhead) {
        const auto& runs = decks[currentFloor - 1];
        glPushMatrix();
        glTranslatef(0.f, getFloorY(), 0.f);
        glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
        glDisable(GL_COLOR_MATERIAL);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        const GLfloat fill[] = { 0.30f, 0.30f, 0.30f, 1.f };
        glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, fill);
        for (const auto& run : runs) {
            if (!run.mesh) continue;
            // Skip far hull segments behind deck partitions during first-person play.
            if (!overhead && distanceSquared(run.bounds, playerX, playerZ) > 28.f * 28.f) continue;
            glCallList(run.mesh);
        }
        glPopAttrib();
        glPopMatrix();
    }

    void load(int floor) {
        wallPhoto::materials.clear();
        std::wstring exeDir;
        wchar_t exe[MAX_PATH]; DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            exeDir.assign(exe, n);
            exeDir.resize(exeDir.find_last_of(L"/\\") + 1);
        }
        std::vector<SOR_Triangle> triangles;
        std::vector<size_t> parts;
        for (const auto& dir : std::vector<std::wstring>{ L"", exeDir, exeDir + L"../", exeDir + L"../../" }) {
            const auto obj = dir + (floor == 1 ? L"maze_1_fin.obj" : L"maze_2_fin.obj");
            std::ifstream in(obj.c_str());
            if (!in) continue;
            std::string line, type;
            while (std::getline(in, line)) {
                std::istringstream fields(line); fields >> type;
                if (type == "mtllib") { loadMaterials(dir + wide(restOfLine(fields)), floor); break; }
            }
            std::string variant = "Maya mesh UV v1";
            for (const auto& m : wallPhoto::materials) { variant += '\0'; variant += m.name; }
            assetCache::Key key(obj, variant);
            if (!assetCache::readMesh(key, triangles, parts) && readObjTriangles(obj.c_str(), triangles, &parts, floor))
                assetCache::writeMesh(key, triangles, parts);
            break;
        }
        if (triangles.empty()) {
            std::fprintf(stderr, "Deck %d: maze_%d_fin.obj was not found or was empty.\n", floor, floor);
            return;
        }
        fit(triangles, parts, floor);
    }
    void drawSeawater(const Opening& p, float fy, float time)
    {
        const float outside = p.innerFace - p.sign * CELL;
        const float phase = time * 0.66f + p.along;
        // Shade the edge of the cut through the steel, then the water outside it.
        glBegin(GL_QUAD_STRIP);
        for (int i = 0;i <= 36;++i) {
            float a = 2 * PI * i / 36, sy = sinf(a);
            const float u = p.along + p.radius * cosf(a), y = fy + p.y + p.ry * sy;
            const float shimmer = 0.5f + 0.5f * sinf(phase + sy * 3.f + cosf(a) * 1.7f);
            glColor3f(0.07f, 0.26f + 0.07f * shimmer, 0.33f + 0.07f * shimmer);
            portVertex(p, u, y, p.front - p.sign * 0.02f);
            glColor3f(0.09f, 0.44f + 0.06f * sy, 0.54f + 0.08f * sy);
            portVertex(p, u, y, outside);
        }
        glEnd();
        glBegin(GL_TRIANGLE_FAN);
        glColor3f(0.26f, 0.69f + 0.035f * sinf(phase), 0.78f);
        portVertex(p, p.along, fy + p.y, outside);
        for (int i = 0;i <= 36;++i) {
            float a = 2 * PI * i / 36, v = sinf(a);
            glColor3f(0.11f + 0.05f * v, 0.50f + 0.11f * v, 0.61f + 0.12f * v);
            portVertex(p, p.along + p.radius * cosf(a), fy + p.y + p.ry * v, outside);
        }
        glEnd();
    }

    float lightReach(const Opening& p)
    {
        const float maxLength = 3.55f;
        for (float d = 0.12f;d < maxLength;d += 0.12f) {
            const float depth = p.front + p.sign * d;
            const float width = p.radius * (0.82f + 0.58f * d / maxLength);
            for (float u : {p.along - width, p.along, p.along + width}) {
                const int col = int((p.side < North ? depth : u) / CELL), row = int((p.side < North ? u : depth) / CELL);
                if (row < 0 || row >= getRows() || col < 0 || col >= getCols() || getMazeRow(row)[col] == '#')
                    return fmaxf(0.f, d - 0.12f);
            }
        }
        return maxLength;
    }

    void drawShaft(const Opening& p, float fy, float t, float length)
    {
        if (length < 0.3f) return;
        const float phase = p.along * 0.71f + t * 0.46f;
        // Several soft light ribbons drift through the suspended water particles.
        for (int ribbon = 0;ribbon < 4;++ribbon) {
            const float lane = (ribbon - 1.5f) / 2.f;
            for (int half = 0;half < 2;++half) {
                glBegin(GL_TRIANGLE_STRIP);
                for (int k = 0;k <= 16;++k) {
                    const float u = k / 16.f;
                    const float wave = sinf(phase + u * 4.f + ribbon);
                    const float width = p.radius * (0.24f + 0.42f * u);
                    const float center = p.along + p.radius * (lane * (0.64f + 0.22f * u) + wave * (0.04f + 0.13f * u));
                    const float y = fy + p.y * (1.f - 0.90f * u) + p.ry * (0.26f * lane + 0.10f * u * wave);
                    const float opacity = (1.f - u) * (0.12f + 0.036f * wave);
                    for (int j = half;j <= half + 1;++j) {
                        glColor4f(0.41f, 0.80f, 0.93f, j == 1 ? opacity : 0.f);
                        portVertex(p, center + (j - 1) * width, y, p.front + p.sign * (0.012f + u * length));
                    }
                }
                glEnd();
            }
        }
        glPointSize(1.7f);
        glBegin(GL_POINTS);
        for (int i = 0;i < 25;++i) {
            const float u = fmodf(i * 0.618f + t * 0.048f, 1.f);
            const float spread = sinf(i * 5.37f + phase * 0.44f);
            glColor4f(0.58f, 0.84f, 0.93f, 0.22f * sinf(PI * u));
            portVertex(p, p.along + spread * p.radius * (0.7f + u * 0.4f),
                fy + p.y * (1.f - 0.88f * u) + 0.17f * sinf(phase + i * 1.6f), p.front + p.sign * u * length);
        }
        glEnd();
        // The far end of the shaft makes a soft moving caustic on the corridor floor.
        glBegin(GL_TRIANGLE_FAN);
        const float center = p.front + p.sign * length * 0.75f;
        glColor4f(0.36f, 0.76f, 0.88f, 0.17f + 0.03f * sinf(phase));
        portVertex(p, p.along, fy + 0.05f, center);
        for (int i = 0;i <= 32;++i) {
            const float a = i * 2 * PI / 32;
            glColor4f(0.32f, 0.71f, 0.84f, 0.f);
            portVertex(p, p.along + p.radius * 1.3f * cosf(a), fy + 0.05f,
                center + p.sign * length * 0.24f * sinf(a));
        }
        glEnd();
    }

    void drawWindowLight(bool overhead)
    {
        const float fy = getFloorY(), t = getElapsedSeconds();
        glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_POINT_BIT);
        glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        for (const auto& p : windows[currentFloor - 1])
            drawSeawater(p, fy, t);
        if (!overhead) {
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
            for (auto& p : windows[currentFloor - 1]) {
                const float dx = (p.side < North ? p.front : p.along) - playerX;
                const float dz = (p.side < North ? p.along : p.front) - playerZ;
                if (dx * dx + dz * dz >= 28.f * 28.f) continue;
                if (p.reach < 0.f) p.reach = lightReach(p);
                drawShaft(p, fy, t, p.reach);
            }
        }
        glPopAttrib();
    }
} // namespace deckHull

void drawMaze(bool overhead = false)
{
    float floorY = getFloorY();
    int rows = getRows(), cols = getCols();

    drawDeckFloor(rows, cols, floorY);

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            float x = col * CELL, z = row * CELL;
            char tile = getMazeRow(row)[col];

            if (tile == '#') {
                drawWall(x, z, floorY);
            }
            else if (overhead) continue;
            else if (currentFloor == 1) {
                if (hasUncollectedTreasure(row, col)) {
                    glPushMatrix();
                    glTranslatef(x + CELL * 0.5f, floorY, z + CELL * 0.5f);
                    // Face the open approach to this dead end.
                    if (floor1[row - 1][col] != '#') glRotatef(180.0f, 0, 1, 0);
                    else if (floor1[row][col - 1] != '#') glRotatef(-90.0f, 0, 1, 0);
                    else if (floor1[row][col + 1] != '#') glRotatef(90.0f, 0, 1, 0);
                    // Keep the lid and handles inside the tile, including after the chest turns.
                    glScalef(1.48f, 1.55f, 2.12f);
                    drawTreasureChest();
                    glPopMatrix();
                }
                if (tile == 'U') {
                    glPushMatrix();
                    glTranslatef(x + CELL * 0.5f, floorY, z + STAIR_WIDTH * 0.5f);
                    drawStaircase(0.0f, 0.0f, 0.0f, stairUnlocked);
                    glPopMatrix();
                }
            }
            else if (tile == 'E' && !submarineBoarded) {
                drawRescueSubmarine(x, floorY, z);
            }
        }
    }

    deckHull::draw(overhead);
    if (overhead) { deckHull::drawWindowLight(true); return; }

    drawWaterCaustics(floorY);
    drawSORModel(floorY); // 사용자가 추가한 SOR OBJ 모델
    drawCeilingAndBeams(floorY);
}

// ------------------------------------------------------------
// 충돌 판정
// ------------------------------------------------------------
// ------------------------------------------------------------
// 장애물 충돌 및 계단 점프
// ------------------------------------------------------------
bool circleHits(float x, float z, float ox, float oz, float radius)
{
    float dx = x - ox, dz = z - oz;
    float limit = PLAYER_RADIUS + radius;
    return dx * dx + dz * dz < limit * limit;
}

void getStairOrigin(float& x, float& z)
{
    // U 타일(row 27, col 13)을 계단의 기준점으로 사용한다.
    x = STAIR_COL * CELL + CELL * 0.5f;
    z = STAIR_ROW * CELL + STAIR_WIDTH * 0.5f;
}

float getStairGroundHeight(float x, float z)
{
    if (currentFloor != 1 || !stairUnlocked) return 0.0f;

    float sx, sz;
    getStairOrigin(sx, sz);

    const int stepCount = STAIR_STEP_COUNT;
    const float run = STAIR_RUN;
    const float treadDepth = 0.48f;
    const float treadWidth = STAIR_WIDTH;
    const float rise = FLOOR2_Y / (float)stepCount;
    const float startX = sx + STAIR_START_OFFSET;
    const float firstEdge = startX - 0.42f;
    const float topLandingStart =
        startX + run * (float)(stepCount - 1) + 0.20f;
    const float topLandingEnd = topLandingStart + 1.55f;

    // 계단의 양쪽 난간 안쪽에서만 계단 높이를 적용한다.
    if (fabsf(z - sz) > treadWidth * 0.5f - PLAYER_RADIUS)
        return 0.0f;
    if (x < firstEdge || x > topLandingEnd)
        return 0.0f;

    // 진입 발판은 1층 바닥 높이와 연결한다.
    if (x < startX - treadDepth * 0.5f)
        return 0.0f;

    // 각 디딤판의 실제 앞 모서리에서 한 단씩 높이가 올라가도록 계산한다.
    // 완만한 램프가 아니라 발판마다 높이가 유지되는 계단형 높이 프로파일이다.
    const float blendWidth = 0.11f;
    float height = 0.0f;

    for (int i = 0; i < stepCount; ++i) {
        const float riserX = startX + run * (float)i - treadDepth * 0.5f;
        const float lower = riserX - blendWidth * 0.5f;
        const float upper = riserX + blendWidth * 0.5f;
        const float stepTop = rise * (float)(i + 1);

        if (x >= upper) {
            height = stepTop;
        }
        else if (x > lower && x < upper) {
            const float t = (x - lower) / blendWidth;
            const float smooth = t * t * (3.0f - 2.0f * t);
            height = rise * (float)i + rise * smooth;
            break;
        }
        else {
            break;
        }
    }

    if (x >= topLandingStart)
        height = FLOOR2_Y;

    if (height < 0.0f) height = 0.0f;
    if (height > FLOOR2_Y) height = FLOOR2_Y;
    return height;
}

bool hitsMapObject(float x, float z)
{
    // SOR OBJ 모델과의 원형 근사 충돌
    if (sorModelLoaded && currentFloor == SOR_MODEL_FLOOR) {
        float mx, mz;
        getSORModelPosition(mx, mz);
        if (circleHits(x, z, mx, mz, SOR_MODEL_SCALE * 0.95f))
            return true;
    }

    if (currentFloor == 1) {
        // 아직 획득하지 않은 보물 상자도 장애물로 처리
        for (int i = 0; i < TOTAL_TREASURES; ++i) {
            if (!treasureCollected[i]) {
                float tx = treasureCol[i] * CELL + CELL * 0.5f;
                float tz = treasureRow[i] * CELL + CELL * 0.5f;
                if (circleHits(x, z, tx, tz, 0.34f)) return true;
            }
        }
    }
    else if (currentFloor == 2) {
        // 잠수정 선체에 파고들지 않도록 충돌 처리 (정면 접근 공간은 확보)
        if (circleHits(x, z, RESCUE_SUB_X, RESCUE_SUB_Z, 0.72f))
            return true;
    }
    return false;
}

bool canPlayerOccupy(float x, float z)
{
    if (deckHull::blocks(x, z)) return false;
    float floorY = getFloorY();
    (void)floorY;
    int rows = getRows(), cols = getCols();

    bool stairExitLane = false;
    if (currentFloor == 1 && stairUnlocked) {
        float sx, sz;
        getStairOrigin(sx, sz);
        stairExitLane = (fabsf(z - sz) <= STAIR_WIDTH * 0.5f - PLAYER_RADIUS &&
            x >= sx - 5.35f && x <= cols * CELL + 2.8f);
    }

    // 계단은 보물 3개를 모아 잠금 해제하기 전에는 통과할 수 없는 구조물이다.
    // 잠긴 상태에서도 플레이어가 계단 메시 아래로 빠져나가지 않도록 입구를 막는다.
    if (currentFloor == 1) {
        float sx, sz;
        getStairOrigin(sx, sz);
        const float stairStartX = sx + STAIR_START_OFFSET - 0.42f;
        const float stairEndX = sx + STAIR_START_OFFSET + STAIR_RUN * (STAIR_STEP_COUNT - 1) + 1.55f;
        const bool insideStairLane =
            fabsf(z - sz) < STAIR_WIDTH * 0.5f + PLAYER_RADIUS &&
            x >= stairStartX && x <= stairEndX;

        if (insideStairLane && !stairUnlocked)
            return false;
    }
    if (x - PLAYER_RADIUS < 0.0f || z - PLAYER_RADIUS < 0.0f ||
        (!stairExitLane && x + PLAYER_RADIUS >= cols * CELL) ||
        z + PLAYER_RADIUS >= rows * CELL)
        return false;

    if (hitsMapObject(x, z)) return false;

    int minCol = (int)floor((x - PLAYER_RADIUS) / CELL);
    int maxCol = (int)floor((x + PLAYER_RADIUS) / CELL);
    int minRow = (int)floor((z - PLAYER_RADIUS) / CELL);
    int maxRow = (int)floor((z + PLAYER_RADIUS) / CELL);

    for (int row = minRow; row <= maxRow; ++row) {
        for (int col = minCol; col <= maxCol; ++col) {
            if (row < 0 || row >= rows || col < 0)
                return false;
            // 잠금 해제된 계단 통로에서는 맵 오른쪽 경계 밖으로 나가는 이동을 허용한다.
            if (col >= cols) {
                if (stairExitLane && row >= STAIR_ROW && row < STAIR_ROW + STAIR_ROWS)
                    continue;
                return false;
            }
            if (stairExitLane && row >= STAIR_ROW && row < STAIR_ROW + STAIR_ROWS && col == cols - 1)
                continue; // 계단 출구를 막는 외벽 충돌만 통과
            if (getMazeRow(row)[col] != '#')
                continue;

            float left = col * CELL, right = left + CELL;
            float top = row * CELL, bottom = top + CELL;
            float closestX = (x < left) ? left : ((x > right) ? right : x);
            float closestZ = (z < top) ? top : ((z > bottom) ? bottom : z);
            float dx = x - closestX, dz = z - closestZ;
            if (dx * dx + dz * dz < PLAYER_RADIUS * PLAYER_RADIUS)
                return false;
        }
    }
    return true;
}

float distance2D(float x1, float z1, float x2, float z2)
{
    float dx = x1 - x2, dz = z1 - z2;
    return sqrtf(dx * dx + dz * dz);
}

void collectTreasureIfNear()
{
    if (currentFloor != 1) return;

    for (int i = 0; i < TOTAL_TREASURES; ++i) {
        if (treasureCollected[i]) continue;
        float tx = treasureCol[i] * CELL + CELL * 0.5f;
        float tz = treasureRow[i] * CELL + CELL * 0.5f;
        if (static_cast<int>(playerZ / CELL) == treasureRow[i] &&
            static_cast<int>(playerX / CELL) == treasureCol[i] &&
            distance2D(playerX, playerZ, tx, tz) < 1.05f) {
            treasureCollected[i] = true;
            audio::treasure.play(false);
            ++treasureCount;
            spawnTreasureBurst(tx, getFloorY(), tz);
            char msg[128];
            sprintf_s(msg, "TREASURE FOUND!  %d / %d", treasureCount, TOTAL_TREASURES);
            setMessage(msg);
            if (treasureCount >= TOTAL_TREASURES) {
                stairUnlocked = true;
                setMessage("All treasures found! At the foot of the stairs, tap SPACE to jump up to Deck 2.");
            }
        }
    }
}

void enterSecondFloor()
{
    if (!stairUnlocked) {
        setMessage("The staircase is locked. Find all 3 treasures first.");
        return;
    }
    currentFloor = 2;
    audio::enterDeck(2);
    playerX = 3.0f;
    playerZ = 3.0f;
    playerJumpHeight = 0.0f;
    playerJumpVelocity = 0.0f;
    stairHop = false;
    playerStairHeight = 0.0f;
    stairWalkPhase = 0.0f;
    playerAngle = 0.0f;
    cameraPitch = 0.0f;
    npcX = NPC_SPAWN_X;
    npcZ = NPC_SPAWN_Z;
    npcHunting = false;
    npcWalkTime = 0.0f;
    npcFacingAngle = 180.0f;
    oxygenStartTime = getElapsedSeconds(); // 2층은 1분 산소 제한으로 새로 시작
    setMessage("Find the rescue submarine. Stay out of sight!");
}

bool canBoardRescueSub()
{
    return currentFloor == 2 && npcHunting && int(playerX / CELL) == RESCUE_COL &&
        playerZ <= RESCUE_SUB_Z && distance2D(playerX, playerZ, RESCUE_SUB_X, RESCUE_SUB_Z) <= 1.45f;
}

void interact()
{
    if (gameWon || gameLost || submarineBoarded) return;

    if (currentFloor == 1) {
        int row = (int)(playerZ / CELL);
        int col = (int)(playerX / CELL);
        if (row >= 0 && row < FLOOR1_ROWS && col >= 0 && col < FLOOR1_COLS &&
            floor1[row][col] == 'U') {
            if (!stairUnlocked)
                setMessage("The staircase is locked. Find all 3 treasures first.");
            else
                setMessage("Tap SPACE on the staircase to hop up to Deck 2.");
        }
        else
            setMessage("Explore the cargo deck and collect all treasures.");
    }
    else {
        if (canBoardRescueSub()) {
            // E를 누르면 즉시 결과 화면으로 끝내지 않고 잠수정 내부 시점으로 전환한다.
            submarineBoarded = true;
            submarineBoardingStartTime = getElapsedSeconds();
            audio::board();
            keyW = keyA = keyS = keyD = false;
            setMessage("BOARDING RESCUE SUBMARINE...");
        }
        else {
            setMessage("Keep moving! Find the rescue submarine and press E to board.");
        }
    }
}

// ------------------------------------------------------------
// 2층 추격 NPC
// ------------------------------------------------------------
void drawNPC(float x, float y, float z)
{
    if (abyss::angler) {
        const float phase = npcWalkTime * 4.2f;
        glPushMatrix();
        glTranslatef(x, y + 0.40f + 0.055f * sinf(phase), z);
        glRotatef(npcFacingAngle - 180.0f + 3.0f * sinf(phase), 0, 1, 0);
        glRotatef(2.5f * cosf(phase), 0, 0, 1);
        glCallList(abyss::angler);
        glPopMatrix();
        return;
    }
    // 사람처럼 두 발로 걸어오는 심해 괴물. 이동 속도에 맞춰 팔다리를 흔든다.
    float swing = sinf(npcWalkTime * 8.0f) * 27.0f;
    float armSwing = -swing * 0.85f;

    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(npcFacingAngle, 0.0f, 1.0f, 0.0f);

    // 몸통: 낡고 찢어진 잠수복
    setMaterial(0.055f, 0.075f, 0.075f, 10.0f);
    glPushMatrix();
    glTranslatef(0.0f, 1.05f, 0.0f);
    glScalef(0.58f, 0.82f, 0.34f);
    glutSolidSphere(0.62, 18, 16);
    glPopMatrix();

    // 목과 기형적으로 기울어진 머리
    setMaterial(0.075f, 0.095f, 0.09f, 22.0f);
    glPushMatrix();
    glTranslatef(0.0f, 1.72f, -0.015f);
    glRotatef(-9.0f, 0.0f, 0.0f, 1.0f);
    glutSolidSphere(0.29, 18, 16);
    glPopMatrix();

    // 얼굴의 붉은 눈과 입 틈
    glDisable(GL_LIGHTING);
    glColor3f(0.95f, 0.025f, 0.012f);
    glPointSize(5.5f);
    glBegin(GL_POINTS);
    glVertex3f(-0.105f, 1.75f, -0.275f);
    glVertex3f(0.105f, 1.75f, -0.275f);
    glEnd();
    glColor3f(0.025f, 0.008f, 0.006f);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex3f(-0.075f, 1.58f, -0.27f);
    glVertex3f(0.075f, 1.57f, -0.27f);
    glEnd();
    glEnable(GL_LIGHTING);

    // 어깨에서 회전하는 긴 팔
    setMaterial(0.045f, 0.065f, 0.065f, 8.0f);
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        glTranslatef(side * 0.34f, 1.38f, 0.0f);
        glRotatef(side * armSwing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.39f, 0.0f);
        glPushMatrix();
        glScalef(0.16f, 0.48f, 0.17f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glTranslatef(0.0f, -0.30f, -0.015f);
        glutSolidSphere(0.12, 12, 10);
        glPopMatrix();
    }

    // 다리는 반대 방향으로 번갈아 움직인다.
    setMaterial(0.035f, 0.052f, 0.052f, 6.0f);
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        glTranslatef(side * 0.17f, 0.70f, 0.0f);
        glRotatef(side * swing, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, -0.32f, 0.0f);
        glPushMatrix();
        glScalef(0.19f, 0.62f, 0.22f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glTranslatef(0.0f, -0.34f, -0.07f);
        glPushMatrix();
        glScalef(0.23f, 0.13f, 0.38f);
        glutSolidCube(1.0f);
        glPopMatrix();
        glPopMatrix();
    }

    // 어깨와 등에서 튀어나온 뼈/난파선 파편 실루엣
    setMaterial(0.12f, 0.13f, 0.11f, 4.0f);
    glPushMatrix();
    glTranslatef(0.0f, 1.32f, 0.25f);
    glRotatef(18.0f, 1.0f, 0.0f, 0.0f);
    glScalef(0.42f, 0.12f, 0.12f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix();
}

// Clip a segment to one dimension of a wall tile. A corner contact blocks sight.
bool clipWallAxis(float origin, float delta, float low, float high, float& enter, float& leave)
{
    if (fabsf(delta) < 0.000001f) return origin >= low && origin <= high;
    const float a = (low - origin) / delta, b = (high - origin) / delta;
    enter = fmaxf(enter, fminf(a, b));
    leave = fminf(leave, fmaxf(a, b));
    return enter <= leave;
}

bool clearNPCPath(float x, float z, float clearance)
{
    const float dx = x - npcX, dz = z - npcZ;
    for (int row = 0; row < FLOOR2_ROWS; ++row) {
        for (int col = 0; col < FLOOR2_COLS; ++col) {
            if (floor2[row][col] != '#') continue;
            float enter = 0.0f, leave = 1.0f;
            if (clipWallAxis(npcX, dx, col * CELL - clearance, (col + 1) * CELL + clearance, enter, leave) &&
                clipWallAxis(npcZ, dz, row * CELL - clearance, (row + 1) * CELL + clearance, enter, leave))
                return false;
        }
    }
    return true;
}

bool findNPCWaypoint(float& targetX, float& targetZ)
{
    // 2층 미로에서 BFS로 플레이어까지 이어지는 다음 칸을 찾는다.
    const int N = FLOOR2_ROWS;
    bool visited[N][N] = {};
    int prevR[N][N], prevC[N][N];
    for (int r = 0; r < N; ++r)
        for (int c = 0; c < N; ++c)
            prevR[r][c] = prevC[r][c] = -1;

    int sr = (int)(npcZ / CELL), sc = (int)(npcX / CELL);
    int tr = (int)(targetZ / CELL), tc = (int)(targetX / CELL);
    if (sr < 0 || sr >= N || sc < 0 || sc >= N ||
        tr < 0 || tr >= N || tc < 0 || tc >= N)
        return false;

    int qr[N * N], qc[N * N], head = 0, tail = 0;
    qr[tail] = sr; qc[tail++] = sc;
    visited[sr][sc] = true;
    const int dr[4] = { -1, 1, 0, 0 };
    const int dc[4] = { 0, 0, -1, 1 };

    while (head < tail) {
        int r = qr[head], c = qc[head++];
        if (r == tr && c == tc) break;
        for (int k = 0; k < 4; ++k) {
            int nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nr >= N || nc < 0 || nc >= N ||
                visited[nr][nc] || floor2[nr][nc] == '#')
                continue;
            visited[nr][nc] = true;
            prevR[nr][nc] = r;
            prevC[nr][nc] = c;
            qr[tail] = nr; qc[tail++] = nc;
        }
    }

    if (!visited[tr][tc]) return false;
    int r = tr, c = tc;
    while (!(prevR[r][c] == sr && prevC[r][c] == sc)) {
        if (r == sr && c == sc) return false;
        int pr = prevR[r][c], pc = prevC[r][c];
        if (pr < 0 || pc < 0) return false;
        r = pr; c = pc;
    }
    targetX = c * CELL + CELL * 0.5f;
    targetZ = r * CELL + CELL * 0.5f;
    return true;
}

// Keep the steering goal inside the tile when the player hugs a corner.
float npcTileInterior(float coordinate)
{
    const float start = floorf(coordinate / CELL) * CELL;
    const float inset = NPC_WALL_CLEARANCE + 0.01f;
    return fmaxf(start + inset, fminf(start + CELL - inset, coordinate));
}

void updateNPC(float dt)
{
    if (currentFloor != 2 || gameWon || gameLost || submarineBoarded) return;

    float dx = playerX - npcX, dz = playerZ - npcZ;
    if (!npcHunting && dx * dx + dz * dz <= NPC_SIGHT_RANGE * NPC_SIGHT_RANGE &&
        clearNPCPath(playerX, playerZ, 0.0f)) {
        npcHunting = true;
        audio::startChase();
    }
    if (npcHunting) {
        float x = npcTileInterior(playerX), z = npcTileInterior(playerZ);
        if (!clearNPCPath(x, z, NPC_WALL_CLEARANCE)) {
            if (!findNPCWaypoint(x, z) || !clearNPCPath(x, z, NPC_WALL_CLEARANCE)) {
                x = (floorf(npcX / CELL) + 0.5f) * CELL;
                z = (floorf(npcZ / CELL) + 0.5f) * CELL;
            }
        }
        dx = x - npcX; dz = z - npcZ;
        const float distance = sqrtf(dx * dx + dz * dz);
        if (distance > 0.0001f) {
            const float step = fminf(NPC_CHASE_SPEED * dt, distance);
            npcX += dx * (step / distance);
            npcZ += dz * (step / distance);
            npcFacingAngle = atan2f(dx, dz) * 180.0f / PI + 180.0f;
            npcWalkTime += step / NPC_CHASE_SPEED;
        }

        dx = playerX - npcX; dz = playerZ - npcZ;
        if (dx * dx + dz * dz < NPC_CATCH_DISTANCE * NPC_CATCH_DISTANCE &&
            clearNPCPath(playerX, playerZ, 0.0f)) {
            gameLost = true;
            setMessage("CAUGHT! Press R to try again.");
            return;
        }
    }

}


// ------------------------------------------------------------
// 플레이어 이동
// ------------------------------------------------------------
void movePlayer(float forwardAmount, float strafeAmount, float dt)
{
    if (gameWon || gameLost) return;

    float forwardX = sinf(playerAngle);
    float forwardZ = cosf(playerAngle);
    float rightX = cosf(playerAngle);
    float rightZ = -sinf(playerAngle);

    float len = sqrtf(forwardAmount * forwardAmount +
        strafeAmount * strafeAmount);
    if (len > 1.0f) {
        forwardAmount /= len;
        strafeAmount /= len;
    }

    const float speed = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? DASH_SPEED : MOVE_SPEED;
    float dx = (forwardX * forwardAmount + rightX * strafeAmount) * speed * dt;
    float dz = (forwardZ * forwardAmount + rightZ * strafeAmount) * speed * dt;

    float maxStep = PLAYER_RADIUS * 0.35f;
    int steps = (int)ceilf(sqrtf(dx * dx + dz * dz) / maxStep);
    if (steps < 1) steps = 1;
    float sx = dx / steps, sz = dz / steps;

    for (int i = 0; i < steps; ++i) {
        float candidateX = playerX + sx;
        if (canPlayerOccupy(candidateX, playerZ)) playerX = candidateX;
        float candidateZ = playerZ + sz;
        if (canPlayerOccupy(playerX, candidateZ)) playerZ = candidateZ;
    }

    collectTreasureIfNear();
    glutPostRedisplay();
}

// ------------------------------------------------------------
// 홀로그램 HUD 공통 도형
// ------------------------------------------------------------
namespace hullHud {
    struct Point { float x, y; };
    constexpr int stripWidth = 1024, stripHeight = 64;

    float grain(unsigned x, unsigned y)
    {
        unsigned bits = x * 0x9e3779b9u + y * 0x85ebca6bu + 173u;
        bits ^= bits >> 16;
        bits *= 0x7feb352du;
        bits ^= bits >> 15;
        return float(bits & 65535u) / 65535.0f;
    }

    // Periodic noise keeps adjoining pieces of painted steel free of texture seams.
    float patina(int x, int y, int step)
    {
        const int col = x / step, row = y / step;
        const int nextCol = (col + 1) % (stripWidth / step), nextRow = (row + 1) % (stripHeight / step);
        const float u = float(x % step) / step, v = float(y % step) / step;
        const float a = (1 - u) * grain(col, row) + u * grain(nextCol, row);
        const float b = (1 - u) * grain(col, nextRow) + u * grain(nextCol, nextRow);
        return (1 - v) * a + v * b;
    }

    GLuint steelTexture()
    {
        static GLuint texture = 0;
        if (texture) return texture;
        std::vector<unsigned char> rgb(stripWidth * stripHeight * 3);
        for (int y = 0; y < stripHeight; ++y) for (int x = 0; x < stripWidth; ++x) {
            const float coarse = patina(x, y, 16), fine = patina((x + 53) % stripWidth, (y + 13) % stripHeight, 4), grit = grain(x, y);
            const float edge = fabsf((y - 31.5f) / 31.5f);
            const float wear = 0.50f * coarse + 0.30f * fine + 0.20f * grit + 0.15f * edge * edge;
            const float rough = 36 * (grit - 0.5f) + 29 * (fine - 0.5f) + 19 * (coarse - 0.5f);
            float r = 42 + rough, g = 78 + rough, b = 82 + rough;
            if (wear > 0.637f) {
                const float oxide = 0.60f * fine + 0.40f * grit;
                r = 77 + 108 * oxide; g = 38 + 62 * grit; b = 22 + 33 * grit;
            }
            else if (wear > 0.623f) {
                r = 100 + rough; g = 106 + rough; b = 94 + rough;
            }
            const size_t i = (y * stripWidth + x) * 3;
            rgb[i] = (unsigned char)fmaxf(0, r);
            rgb[i + 1] = (unsigned char)g;
            rgb[i + 2] = (unsigned char)b;
        }
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, stripWidth, stripHeight, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        return texture;
    }

    void outline(const Point* p, int n)
    {
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < n; ++i) glVertex2f(p[i].x, p[i].y);
        glEnd();
    }

    void steelBand(const Point* outer, const Point* inner, int count, float v0 = 0.f, float v1 = 1.f)
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, steelTexture());
        glColor3f(1, 1, 1);
        glBegin(GL_QUADS);
        float u = 0.16f;
        for (int i = 0; i < count; ++i) {
            const int j = (i + 1) % count;
            const float dx = outer[j].x - outer[i].x, dy = outer[j].y - outer[i].y;
            const float end = u + sqrtf(dx * dx + dy * dy) / (stripWidth * .72f);
            glTexCoord2f(u, v0);   glVertex2f(outer[i].x, outer[i].y);
            glTexCoord2f(end, v0); glVertex2f(outer[j].x, outer[j].y);
            glTexCoord2f(end, v1); glVertex2f(inner[j].x, inner[j].y);
            glTexCoord2f(u, v1);   glVertex2f(inner[i].x, inner[i].y);
            u = end;
        }
        glEnd();
        glDisable(GL_TEXTURE_2D);
        glLineWidth(1);
        glColor3f(0.28f, 0.36f, 0.37f); outline(outer, count);
        glColor3f(0.16f, 0.71f, 0.77f); outline(inner, count);
    }

    void rivet(float x, float y, float radius)
    {
        // Off-centre highlights make the iron heads read as domes on narrow rails.
        glColor3f(0.055f, 0.065f, 0.065f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(x, y);
        for (int i = 0; i <= 12; ++i) {
            const float a = i * (2 * PI / 12);
            glVertex2f(x + radius * cosf(a), y + radius * sinf(a));
        }
        glEnd();
        glBegin(GL_TRIANGLE_FAN);
        glColor3f(0.85f, 0.82f, 0.66f); glVertex2f(x - radius * .30f, y + radius * .34f);
        for (int i = 0; i <= 12; ++i) {
            const float a = i * (2 * PI / 12), nx = cosf(a), ny = sinf(a);
            const float light = 0.23f + 0.15f * (ny - nx);
            glColor3f(light + .07f, light + .05f, light + .015f);
            glVertex2f(x + radius * .78f * nx, y + radius * .78f * ny);
        }
        glEnd();
    }

    // Convex lap plates have an unlit lower edge to separate overlapping pieces.
    void plate(const Point* p, int n)
    {
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, steelTexture());
        glColor3f(.86f, .92f, .91f);
        glBegin(GL_POLYGON);
        for (int i = 0; i < n; ++i) {
            glTexCoord2f(p[i].x / (stripWidth * .72f) + .47f, p[i].y / 46.f + .36f);
            glVertex2f(p[i].x, p[i].y);
        }
        glEnd();
        glDisable(GL_TEXTURE_2D);
        glColor3f(.07f, .09f, .09f); outline(p, n);
    }

    void lapJoint(float x, float y, float angle)
    {
        glPushMatrix(); glTranslatef(x, y, 0); glRotatef(angle, 0, 0, 1);
        const Point strip[] = { { -15,-8 },{ 15,-8 },{ 15,8 },{ -15,8 } };
        plate(strip, 4);
        glColor3f(.40f, .40f, .34f);
        glBegin(GL_LINES); glVertex2f(-15, 8); glVertex2f(15, 8); glEnd();
        rivet(-7, 0, 4); rivet(7, 0, 4);
        glPopMatrix();
    }

    void visor(float screenW, float screenH)
    {
        const float scale = fminf(screenW / 1440.f, screenH / 900.f);
        if (scale <= 0) return;
        const float w = screenW / scale, h = screenH / scale;
        glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT | GL_LINE_BIT);
        glPushMatrix(); glScalef(scale, scale, 1);
        const Point outer[] = { { 1,h - 24 },{ 24,h - 1 },{ w - 24,h - 1 },{ w - 1,h - 24 },{ w - 1,79 },
            { w - 15,61 },{ w * .84f,2 },{ w * .535f,2 },{ w * .50f,14 },{ w * .465f,2 },{ w * .16f,2 },{ 15,61 },{ 1,79 } };
        const Point inner[] = { { 19,h - 33 },{ 33,h - 19 },{ w - 33,h - 19 },{ w - 19,h - 33 },{ w - 19,85 },
            { w - 29,77 },{ w * .84f,20 },{ w * .535f,20 },{ w * .50f,33 },{ w * .465f,20 },{ w * .16f,20 },{ 29,77 },{ 19,85 } };
        // Black gasket seals the space behind the angled lower rails.
        glColor4f(.008f, .015f, .017f, .94f);
        glBegin(GL_QUAD_STRIP);
        for (int i = 4; i <= 12; ++i) {
            glVertex2f(outer[i].x, outer[i].y); glVertex2f(outer[i].x, 0);
        }
        glEnd();
        steelBand(outer, inner, 13);
        for (int side = 0; side < 2; ++side) {
            glPushMatrix();
            if (side) { glTranslatef(w, 0, 0); glScalef(-1, 1, 1); }
            const Point corner[] = { { 2,h - 53 },{ 2,h - 22 },{ 22,h - 2 },{ 65,h - 2 },{ 54,h - 15 },{ 16,h - 53 } };
            plate(corner, 6); rivet(11, h - 37, 4.4f); rivet(37, h - 10, 4.4f);
            const Point foot[] = { { 2,100 },{ 59,69 },{ 53,62 },{ 14,61 },{ 2,78 } };
            plate(foot, 5); rivet(12, 84, 4.2f); rivet(30, 70, 4.2f);
            lapJoint(w * .26f, h - 10, 0);
            lapJoint(10, h * .40f, 90); lapJoint(10, h * .70f, 90);
            lapJoint(w * .28f, 11, 0);
            glPopMatrix();
        }
        glPopMatrix(); glPopAttrib();
    }
} // namespace hullHud

void hudPanel(float x, float y, float w, float h)
{
    using hullHud::Point;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D);
    glColor4f(.014f, .055f, .068f, .89f);
    glRectf(x, y, x + w, y + h);

    const float lip = 3.5f;
    const Point outer[] = { { x,y },{ x + w,y },{ x + w,y + h },{ x,y + h } };
    const Point inner[] = { { x + lip,y + lip },{ x + w - lip,y + lip },{ x + w - lip,y + h - lip },{ x + lip,y + h - lip } };
    hullHud::steelBand(outer, inner, 4, .04f, .19f);
    for (int i = 0; i < 4; ++i) {
        const float sx = (i == 0 || i == 3) ? 1.f : -1.f;
        const float sy = i < 2 ? 1.f : -1.f;
        const Point c = outer[i];
        const Point clip[] = { c,{ c.x + sx * 11,c.y },{ c.x + sx * 4,c.y + sy * 8 },{ c.x,c.y + sy * 11 } };
        hullHud::plate(clip, 4);
        hullHud::rivet(c.x + sx * 3.7f, c.y + sy * 3.7f, 2.4f);
    }
    glPopAttrib();
}


void hudText(float x, float y, const char* text, void* font = GLUT_BITMAP_HELVETICA_12)
{
    glRasterPos2f(x, y);
    for (const char* p = text; *p; ++p)
        glutBitmapCharacter(font, *p);
}

void hudCircle(float cx, float cy, float radius)
{
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 36; ++i) {
        float a = 2.0f * PI * i / 36.0f;
        glVertex2f(cx + cosf(a) * radius, cy + sinf(a) * radius);
    }
    glEnd();
}

void drawOxygenMaskIcon(float cx, float cy)
{
    // 다이버의 전면 마스크: 넓은 고글 프레임과 좌우 렌즈
    glColor3f(0.30f, 0.94f, 1.0f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(cx - 23, cy + 9);
    glVertex2f(cx - 17, cy + 17);
    glVertex2f(cx + 17, cy + 17);
    glVertex2f(cx + 23, cy + 9);
    glVertex2f(cx + 19, cy - 8);
    glVertex2f(cx + 7, cy - 15);
    glVertex2f(cx - 7, cy - 15);
    glVertex2f(cx - 19, cy - 8);
    glEnd();
    hudCircle(cx - 10, cy + 3, 8.0f);
    hudCircle(cx + 10, cy + 3, 8.0f);

    // 코 브리지와 호흡 밸브
    glBegin(GL_LINE_STRIP);
    glVertex2f(cx - 3, cy + 5); glVertex2f(cx, cy - 2);
    glVertex2f(cx + 3, cy + 5);
    glEnd();
    glBegin(GL_LINE_LOOP);
    glVertex2f(cx - 7, cy - 13); glVertex2f(cx + 7, cy - 13);
    glVertex2f(cx + 5, cy - 22); glVertex2f(cx - 5, cy - 22);
    glEnd();

    // 머리 뒤로 고정되는 스트랩
    glBegin(GL_LINE_STRIP);
    glVertex2f(cx - 21, cy + 8); glVertex2f(cx - 29, cy + 12);
    glVertex2f(cx - 32, cy + 5);
    glEnd();
    glBegin(GL_LINE_STRIP);
    glVertex2f(cx + 21, cy + 8); glVertex2f(cx + 29, cy + 12);
    glVertex2f(cx + 32, cy + 5);
    glEnd();

    // 레귤레이터 호스가 산소통으로 이어짐
    glBegin(GL_LINE_STRIP);
    glVertex2f(cx + 7, cy - 18);
    glVertex2f(cx + 19, cy - 25);
    glVertex2f(cx + 34, cy - 25);
    glVertex2f(cx + 39, cy - 17);
    glEnd();

    // 작은 산소통 실루엣
    glBegin(GL_LINE_LOOP);
    glVertex2f(cx + 39, cy - 15); glVertex2f(cx + 52, cy - 15);
    glVertex2f(cx + 55, cy - 10); glVertex2f(cx + 55, cy + 17);
    glVertex2f(cx + 52, cy + 21); glVertex2f(cx + 39, cy + 21);
    glVertex2f(cx + 36, cy + 17); glVertex2f(cx + 36, cy - 10);
    glEnd();
    glBegin(GL_LINES);
    glVertex2f(cx + 43, cy + 21); glVertex2f(cx + 43, cy + 26);
    glVertex2f(cx + 49, cy + 21); glVertex2f(cx + 49, cy + 26);
    glEnd();
}

// ------------------------------------------------------------
// 홀로그램 HUD 및 미니맵
// ------------------------------------------------------------
void drawHUD()
{
    if (missionIntroStartTime < 0.0f) missionIntroStartTime = getElapsedSeconds();
    char line[160];
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, windowWidth, 0, windowHeight);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const float w = (float)windowWidth;
    const float h = (float)windowHeight;

    // 잠수정 탑승 직후부터 클리어 메시지가 나타나기 전까지는
    // 일반 HUD와 고글 프레임을 모두 숨긴다. display()에서 별도로
    // 그리는 미니맵만 남겨 상승 장면을 깔끔하게 보여준다.
    if (submarineBoarded && !gameWon && !gameLost) {
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_LIGHTING);
        return;
    }

    // 엔딩 화면에서는 일반 HUD와 고글 프레임을 모두 숨기고,
    // 성공/실패 메시지만 충분히 큰 중앙 패널 안에 표시한다.
    if (gameWon || gameLost) {
        const float panelW = fminf(720.0f, w - 48.0f);
        const float panelH = 184.0f;
        const float panelX = (w - panelW) * 0.5f;
        const float panelY = (h - panelH) * 0.5f;

        hudPanel(panelX, panelY, panelW, panelH);

        const char* title = gameWon ? "YOU ESCAPED THE SUNKEN SHIP!" : (oxygenDepleted ? "OUT OF OXYGEN!" : "YOU WERE CAUGHT!");
        const char* detail = gameWon ? "RESCUE SUBMARINE BOARDING COMPLETE" : (oxygenDepleted ? "OXYGEN SUPPLY DEPLETED" : "THE PURSUER CAUGHT YOU");
        const char* restart = "Press R to restart";
        const int titleW = glutBitmapLength(GLUT_BITMAP_HELVETICA_18,
            (const unsigned char*)title);
        const int detailW = glutBitmapLength(GLUT_BITMAP_HELVETICA_18,
            (const unsigned char*)detail);
        const int restartW = glutBitmapLength(GLUT_BITMAP_HELVETICA_18,
            (const unsigned char*)restart);

        glColor3f(gameWon ? 0.30f : 1.0f, gameWon ? 1.0f : 0.20f, 0.28f);
        hudText((w - (float)titleW) * 0.5f, panelY + 126.0f,
            title, GLUT_BITMAP_HELVETICA_18);
        glColor3f(0.55f, 0.95f, 1.0f);
        hudText((w - (float)detailW) * 0.5f, panelY + 82.0f,
            detail, GLUT_BITMAP_HELVETICA_18);
        glColor3f(1.0f, 1.0f, 1.0f);
        hudText((w - (float)restartW) * 0.5f, panelY + 36.0f,
            restart, GLUT_BITMAP_HELVETICA_18);

        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_LIGHTING);
        return;
    }

    // Leave room for the outer steel rail and its corner fasteners.
    const float margin = 46.0f;
    const float topY = h - 112.0f;

    // 상단 좌측: 타이틀과 조작키
    hudPanel(margin, topY, 520.0f, 58.0f);
    glColor3f(0.40f, 0.96f, 1.0f);
    hudText(margin + 14, topY + 37, "TITANIC : LOST SHIP", GLUT_BITMAP_HELVETICA_18);
    glColor3f(0.72f, 0.91f, 0.96f);
    hudText(margin + 14, topY + 17, "WASD MOVE | SHIFT RUN | F LIGHT | E INTERACT | TAB MISSION | R RESTART", GLUT_BITMAP_HELVETICA_10);

    // 상단 우측: 현재 갑판 정보
    const float statusW = 300.0f;
    const float statusX = w - statusW - margin;
    hudPanel(statusX, topY, statusW, 58.0f);
    glColor3f(0.40f, 0.96f, 1.0f);
    hudText(statusX + 13, topY + 37,
        currentFloor == 1 ? "DECK 1  /  TREASURE HUNT" : "DECK 2  /  ESCAPE",
        GLUT_BITMAP_HELVETICA_18);
    glColor3f(0.72f, 0.91f, 0.96f);
    if (currentFloor == 1)
        sprintf_s(line, "TREASURES  %d / %d     LIGHT  %s", treasureCount, TOTAL_TREASURES, flashlightOn ? "ON" : "OFF");
    else {
        float remain = getOxygenRemainingSeconds();
        sprintf_s(line, "TIME LEFT  %d SEC     LIGHT  %s", (int)remain, flashlightOn ? "ON" : "OFF");
    }
    hudText(statusX + 13, topY + 17, line, GLUT_BITMAP_HELVETICA_12);

    // 중앙 상단 미션 목표: 시작 후 5초간 표시하고, 이후에는 TAB을 누르는 동안만 표시
    const bool showMissionObjective = (missionIntroStartTime >= 0.0f &&
        getElapsedSeconds() - missionIntroStartTime < 5.0f) || tabMissionHeld;
    if (showMissionObjective && !gameWon && !gameLost) {
        const float missionW = fminf(600.0f, w - 2.0f * margin - 40.0f);
        const float missionX = (w - missionW) * 0.5f;
        // Keep the objective below the top HUD, inside the unobstructed lens area.
        const float missionY = h - 196.0f;
        hudPanel(missionX, missionY, missionW, 58.0f);
        glColor3f(0.40f, 0.96f, 1.0f);
        hudText(missionX + 18, missionY + 38, "MISSION OBJECTIVE", GLUT_BITMAP_HELVETICA_18);
        glColor3f(1.0f, 0.84f, 0.43f);
        if (currentFloor == 1)
            hudText(missionX + 18, missionY + 15, stairUnlocked ? "Reach the stairs to the upper deck." : "Find all 3 treasures to unlock stairs.", GLUT_BITMAP_HELVETICA_18);
        else
            hudText(missionX + 18, missionY + 15, "Avoid the pursuer and reach the rescue submarine.", GLUT_BITMAP_HELVETICA_18);
    }

    // 우측 상단 다이빙 상태 패널: 원래 세로 비율을 유지하면서 크기를 줄이고 위로 정렬
    {
        const float panelScale = 0.86f;
        const float sideW = 174.0f;
        const float sideH = 286.0f;
        const float sideX = w - sideW * panelScale - margin;
        const float sideY = h - 118.0f - sideH * panelScale;
        glPushMatrix();
        glTranslatef(sideX, sideY, 0.0f);
        glScalef(panelScale, panelScale, 1.0f);
        hudPanel(0.0f, 0.0f, sideW, sideH);
        glColor3f(0.40f, 0.96f, 1.0f);
        hudText(13, sideH - 25, "DIVE STATUS", GLUT_BITMAP_HELVETICA_18);
        glColor3f(0.22f, 0.78f, 0.88f);
        glBegin(GL_LINES);
        glVertex2f(12, sideH - 36); glVertex2f(sideW - 12, sideH - 36);
        glVertex2f(12, 165); glVertex2f(sideW - 12, 165);
        glVertex2f(12, 86); glVertex2f(sideW - 12, 86);
        glEnd();

        glColor3f(0.70f, 0.98f, 1.0f);
        hudText(13, sideH - 61, "TREASURES FOUND");
        glColor3f(1.0f, 0.84f, 0.35f);
        if (currentFloor == 1) {
            sprintf_s(line, "%d / %d", treasureCount, TOTAL_TREASURES);
            // 숫자 표시는 기존 강조 크기를 유지한다.
            hudText(25, sideH - 91, line, GLUT_BITMAP_HELVETICA_18);
        }
        else {
            // 2층의 'MISSION ACTIVE'는 세로 상태 패널의 내부 폭에 맞춰
            // 작은 글꼴로 표시해 오른쪽 테두리를 넘지 않도록 한다.
            sprintf_s(line, "MISSION ACTIVE");
            hudText(18, sideH - 89, line, GLUT_BITMAP_HELVETICA_12);
        }

        glColor3f(0.70f, 0.98f, 1.0f);
        hudText(13, 143, "FLASHLIGHT");
        glColor3f(flashlightOn ? 0.30f : 0.95f, flashlightOn ? 1.0f : 0.72f, 0.35f);
        hudText(25, 116, flashlightOn ? "ON" : "OFF", GLUT_BITMAP_HELVETICA_18);

        glColor3f(0.70f, 0.98f, 1.0f);
        hudText(13, 64, "OXYGEN SUPPLY");
        const int oxygenPercent = getOxygenPercent();
        if (oxygenPercent <= 20) glColor3f(1.0f, 0.25f, 0.18f);
        else if (oxygenPercent <= 45) glColor3f(1.0f, 0.68f, 0.22f);
        else glColor3f(0.42f, 1.0f, 0.82f);
        sprintf_s(line, "%d%%", oxygenPercent);
        hudText(25, 39, line, GLUT_BITMAP_HELVETICA_18);
        for (int i = 0; i < 10; ++i) {
            float bx = 13 + i * 14.0f;
            const bool segmentFilled = oxygenPercent > i * 10;
            if (segmentFilled) {
                glColor4f(0.10f, 0.88f, 0.96f, 0.72f);
                glBegin(GL_QUADS);
                glVertex2f(bx, 15); glVertex2f(bx + 10, 15);
                glVertex2f(bx + 10, 25); glVertex2f(bx, 25);
                glEnd();
            }
            glColor3f(0.22f, 0.92f, 1.0f);
            glBegin(GL_LINE_LOOP);
            glVertex2f(bx, 15); glVertex2f(bx + 10, 15);
            glVertex2f(bx + 10, 25); glVertex2f(bx, 25);
            glEnd();
        }
        glPopMatrix();
    }

    // 기존 하단 중앙의 "Find all..." 알림 바와 좌측 하단 장비 패널은 제거.
    // 미션 목표는 상단 패널 및 TAB 키로만 확인한다.

    if (submarineBoarded && !gameWon) {
        const float elapsed = getElapsedSeconds() - submarineBoardingStartTime;
        hudPanel(w * 0.5f - 190.0f, h * 0.22f, 380.0f, 42.0f);
        glColor3f(0.45f, 0.96f, 1.0f);
        hudText(w * 0.5f - 165.0f, h * 0.22f + 15.0f,
            elapsed < 1.8f ? "ENTERING RESCUE SUBMARINE..." : "RISING TOWARD THE OCEAN SURFACE...", GLUT_BITMAP_HELVETICA_18);
    }
    if (!gameWon && !gameLost && !submarineBoarded && canBoardRescueSub()) {
        hudPanel(w * 0.5f - 190.0f, h * 0.22f, 380.0f, 42.0f);
        glColor3f(0.45f, 0.96f, 1.0f);
        hudText(w * 0.5f - 165.0f, h * 0.22f + 15.0f, "RESCUE SUBMARINE AHEAD - PRESS E", GLUT_BITMAP_HELVETICA_18);
    }

    // 고품질 1인칭 다이빙 마스크 바이저
    // 화면 가장자리의 두꺼운 고무 실링, 금속 림, 나사, 물방울 반사와 하단 레귤레이터를 겹쳐 표현
    if (!submarineBoarded) {
        hullHud::visor(w, h);
        glColor4f(0.01f, 0.045f, 0.055f, 0.98f);
        hudCircle(w * 0.50f, 8.0f, 27.0f);
        glColor4f(0.15f, 0.72f, 0.82f, 0.9f);
        glLineWidth(3.0f);
        hudCircle(w * 0.50f, 8.0f, 23.0f);
        glLineWidth(1.0f);
        glColor4f(0.34f, 0.92f, 1.0f, 0.7f);
        hudCircle(w * 0.50f, 8.0f, 14.0f);
        // 레귤레이터 중앙 통풍구
        glBegin(GL_LINES);
        for (int i = -2; i <= 2; ++i) {
            glVertex2f(w * 0.50f + i * 4.0f, 2);
            glVertex2f(w * 0.50f + i * 4.0f, 14);
        }
        glEnd();
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

void drawMiniMap()
{
    const int rows = getRows(), cols = getCols();
    const float x = 46.0f; // 고글 좌측 고무 프레임과 겹치지 않는 안전 여백
    // 세로형 미로의 종횡비와 타일 크기는 유지하고 패널만 렌즈 안쪽으로 이동
    const float tileSize = fminf(12.0f, fminf(190.0f / cols, 270.0f / rows));
    const float tileW = tileSize;
    const float tileH = tileSize;
    const float mapW = cols * tileW;
    const float mapH = rows * tileH;
    const float panelW = mapW + 30.0f;
    const float panelH = mapH + 66.0f;
    const float y = (float)windowHeight - 112.0f - panelH;

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, windowWidth, 0, windowHeight);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    hudPanel(x, y, panelW, panelH);
    glColor3f(0.42f, 0.96f, 1.0f);
    hudText(x + 12.0f, y + panelH - 19.0f, currentFloor == 1 ? "DIVE MAP / DECK 1" : "DIVE MAP / DECK 2");

    const float mapX = x + 15.0f;
    const float mapY = y + 43.0f;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            char t = getMazeRow(r)[c];
            const bool stairFootprint = (currentFloor == 1 && r >= STAIR_ROW && r < STAIR_ROW + STAIR_ROWS && c >= STAIR_COL - 3 && c <= STAIR_COL + 1);
            if (stairFootprint || t == 'U') glColor3f(1.0f, 0.18f, 0.78f);
            else if (t == '#') glColor3f(0.32f, 0.48f, 0.53f);
            else if (t == 'E') glColor3f(0.20f, 1.0f, 0.42f);
            else if (t == 'K' && currentFloor == 1 && hasUncollectedTreasure(r, c)) glColor3f(1.0f, 0.73f, 0.12f);
            else glColor3f(0.035f, 0.12f, 0.16f);
            const float cellX = mapX + c * tileW;
            const float cellY = mapY + (rows - 1 - r) * tileH;
            glBegin(GL_QUADS);
            glVertex2f(cellX, cellY); glVertex2f(cellX + tileW - 0.8f, cellY);
            glVertex2f(cellX + tileW - 0.8f, cellY + tileH - 0.8f); glVertex2f(cellX, cellY + tileH - 0.8f);
            glEnd();
        }
    }

    const float px = mapX + (playerX / CELL) * tileW;
    const float py = mapY + (rows - playerZ / CELL) * tileH;
    glColor3f(0.10f, 1.0f, 1.0f);
    glPointSize(7.0f);
    glBegin(GL_POINTS); glVertex2f(px, py); glEnd();
    if (currentFloor == 2) {
        const float nx = mapX + (npcX / CELL) * tileW;
        const float ny = mapY + (rows - npcZ / CELL) * tileH;
        glColor3f(1.0f, 0.16f, 0.12f);
        glPointSize(7.0f);
        glBegin(GL_POINTS); glVertex2f(nx, ny); glEnd();
    }

    const float legendY = y + 7.0f;
    glPointSize(5.0f);
    glBegin(GL_POINTS);
    glColor3f(0.10f, 1.0f, 1.0f); glVertex2f(x + 17.0f, legendY + 27.0f);
    if (currentFloor == 1) {
        glColor3f(1.0f, 0.18f, 0.78f); glVertex2f(x + 17.0f, legendY + 16.0f);
        glColor3f(1.0f, 0.73f, 0.12f); glVertex2f(x + 17.0f, legendY + 5.0f);
    }
    else {
        glColor3f(1.0f, 0.16f, 0.12f); glVertex2f(x + 17.0f, legendY + 16.0f);
    }
    glEnd();
    glColor3f(0.65f, 0.91f, 0.96f);
    hudText(x + 27.0f, legendY + 24.0f, "YOU", GLUT_BITMAP_HELVETICA_10);
    if (currentFloor == 1) {
        hudText(x + 27.0f, legendY + 13.0f, "STAIRS", GLUT_BITMAP_HELVETICA_10);
        hudText(x + 27.0f, legendY + 2.0f, "TREASURE", GLUT_BITMAP_HELVETICA_10);
    }
    else hudText(x + 27.0f, legendY + 13.0f, "PURSUER", GLUT_BITMAP_HELVETICA_10);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

// ------------------------------------------------------------
// 카메라와 조명
// ------------------------------------------------------------
void setupLighting(float eyeY)
{
    // 심해 분위기: 전체 환경광을 크게 낮춰 손전등이 눈에 띄게 한다.
    GLfloat ambient[] = { 0.125f, 0.137f, 0.134f, 1.0f };
    GLfloat diffuse[] = { 0.084f, 0.095f, 0.092f, 1.0f };
    GLfloat specular[] = { 0.035f, 0.040f, 0.038f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, specular);
    glEnable(GL_LIGHT0);

    if (flashlightOn) {
        GLfloat white[] = { 0.95f, 0.98f, 1.0f, 1.0f };
        GLfloat pos[] = { playerX, eyeY - 0.06f, playerZ, 1.0f };
        GLfloat dir[] = { sinf(playerAngle) * cosf(cameraPitch),
            sinf(cameraPitch), cosf(playerAngle) * cosf(cameraPitch) };
        glLightfv(GL_LIGHT1, GL_DIFFUSE, white);
        glLightfv(GL_LIGHT1, GL_SPECULAR, white);
        glLightfv(GL_LIGHT1, GL_POSITION, pos);
        glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, dir);
        glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 28.0f);
        glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 18.0f);
        glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 0.7f);
        glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.035f);
        glEnable(GL_LIGHT1);
    }
    else {
        glDisable(GL_LIGHT1);
    }
}

void display()
{
    const float displayElapsed = submarineBoarded
        ? getElapsedSeconds() - submarineBoardingStartTime : 0.0f;
    const bool overheadAscentView = submarineBoarded && displayElapsed >= 1.8f;
    // 수면을 통과할수록 어두운 심해 배경이 밝은 바깥 하늘색으로 바뀐다.
    float skyBlend = 0.0f;
    if (submarineBoarded) {
        skyBlend = (displayElapsed - 5.4f) / 2.2f;
        if (skyBlend < 0.0f) skyBlend = 0.0f;
        if (skyBlend > 1.0f) skyBlend = 1.0f;
        skyBlend = skyBlend * skyBlend * (3.0f - 2.0f * skyBlend);
    }
    const float clearR = 0.002f + 0.36f * skyBlend;
    const float clearG = 0.0025f + 0.62f * skyBlend;
    const float clearB = 0.0028f + 0.78f * skyBlend;
    glClearColor(clearR, clearG, clearB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 상승 장면에서 잠수정이 화면의 주인공이 되도록 화각을 유지한다.
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(overheadAscentView ? 58.0 : 70.0,
        (double)windowWidth / (double)windowHeight, 0.1, 220.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float horizontal = cosf(cameraPitch);
    float dirX = sinf(playerAngle) * horizontal;
    float dirY = sinf(cameraPitch);
    float dirZ = cosf(playerAngle) * horizontal;
    float stairStepBob = (playerStairHeight > 0.02f) ? 0.028f * fabsf(sinf(stairWalkPhase)) : 0.0f;
    float eyeY = getFloorY() + STANDING_EYE_HEIGHT + playerStairHeight + playerJumpHeight + stairStepBob;

    // 탑승 후 1.8초 동안은 조종석 1인칭을 유지하고,
    // 이후 1.25초 동안 카메라가 잠수정에서 빠져나와 미로 위쪽으로 부드럽게 이동한다.
    // 1.8초의 탑승 연출 이후 약 7.2초 동안 수면을 통과해 바깥까지 상승한다.
    float ascentProgress = (displayElapsed - 1.8f) / 7.2f;
    if (ascentProgress < 0.0f) ascentProgress = 0.0f;
    if (ascentProgress > 1.0f) ascentProgress = 1.0f;
    const float ascentEase = ascentProgress * ascentProgress *
        (3.0f - 2.0f * ascentProgress);
    const float subCenterX = RESCUE_SUB_X;
    const float subCenterZ = RESCUE_SUB_Z;
    // 수면 높이(getFloorY()+13)를 확실히 넘어 바깥 공기 중까지 상승한다.
    const float submarineRise = 23.0f * ascentEase;
    const float submarineY = getFloorY() + 0.58f + submarineRise;
    float cameraPullProgress = (displayElapsed - 1.8f) / 1.25f;
    if (cameraPullProgress < 0.0f) cameraPullProgress = 0.0f;
    if (cameraPullProgress > 1.0f) cameraPullProgress = 1.0f;
    const float cameraPullEase = cameraPullProgress * cameraPullProgress *
        (3.0f - 2.0f * cameraPullProgress);

    if (submarineBoarded && !overheadAscentView) {
        // 탑승하는 순간까지는 1인칭: 플레이어 시점에서 조종석으로 전환.
        float blend = displayElapsed / 1.8f;
        if (blend < 0.0f) blend = 0.0f;
        if (blend > 1.0f) blend = 1.0f;
        blend = blend * blend * (3.0f - 2.0f * blend);
        // 잠수정 중심축에 카메라를 배치한다. 기존의 X 오프셋은 선체 바깥 벽 쪽을
        // 바라보게 만들었으므로 제거하고, 전면 유리 돔 안쪽에서 노즈 방향(-Z)을 본다.
        const float cockpitX = subCenterX;
        const float cockpitY = getFloorY() + 0.58f + 0.34f;
        const float cockpitZ = subCenterZ - 0.10f;
        const float camX = playerX + (cockpitX - playerX) * blend;
        const float camY = eyeY + (cockpitY - eyeY) * blend;
        const float camZ = playerZ + (cockpitZ - playerZ) * blend;
        const float lookX = camX + dirX * (1.0f - blend);
        const float lookY = camY + dirY * (1.0f - blend) + 0.04f * blend;
        // 조종석에 들어간 뒤에는 잠수정 노즈가 향하는 -Z 방향으로 시선을 고정한다.
        const float forwardLookZ = cockpitZ + 5.0f;
        const float lookZ = camZ + dirZ * (1.0f - blend) +
            (forwardLookZ - cockpitZ) * blend;
        gluLookAt(camX, camY, camZ, lookX, lookY, lookZ, 0, 1, 0);
    }
    else if (overheadAscentView) {
        // 조종석에서 카메라가 빠져나오는 시작 위치(1인칭 조종석 위치).
        const float cockpitX = subCenterX;
        const float cockpitY = getFloorY() + 0.58f + 0.34f;
        const float cockpitZ = subCenterZ - 0.10f;

        // 최종 카메라: 미로 전체가 아니라 잠수정 주변을 크게 보여주는 근접 3인칭 시점.
        // 카메라는 출구 안쪽에서 잠수정을 내려다보며, 잠수정이 상승할 때 같은 높이 차이로 따라간다.
        // 주변 벽과 통로가 함께 보여 미로 안에서 탈출하는 상황도 유지한다.
        // 잠수정 중심의 가까운 후방 사선 시점. 미로는 아래 배경으로 남기고
        // 화면의 주 피사체는 잠수정이 되도록 카메라 거리를 줄인다.
        const float overheadX = subCenterX - 3.2f;
        const float overheadY = submarineY + 5.0f;
        const float overheadZ = subCenterZ - 8.0f;
        const float overheadLookX = subCenterX;
        const float overheadLookY = submarineY + 0.05f;
        const float overheadLookZ = subCenterZ + 0.35f;

        const float camX = cockpitX + (overheadX - cockpitX) * cameraPullEase;
        const float camY = cockpitY + (overheadY - cockpitY) * cameraPullEase;
        const float camZ = cockpitZ + (overheadZ - cockpitZ) * cameraPullEase;
        // 시선도 잠수정에서 미로 중앙으로 천천히 이동시켜 갑작스러운 컷을 방지.
        const float cockpitLookX = cockpitX;
        const float cockpitLookY = cockpitY + 0.04f;
        const float cockpitLookZ = cockpitZ + 5.0f;
        const float lookX = cockpitLookX + (overheadLookX - cockpitLookX) * cameraPullEase;
        const float lookY = cockpitLookY + (overheadLookY - cockpitLookY) * cameraPullEase;
        const float lookZ = cockpitLookZ + (overheadLookZ - cockpitLookZ) * cameraPullEase;
        gluLookAt(camX, camY, camZ, lookX, lookY, lookZ, 0, 1, 0);
    }
    else {
        gluLookAt(playerX, eyeY, playerZ,
            playerX + dirX, eyeY + dirY, playerZ + dirZ,
            0, 1, 0);
    }

    // 은은한 청록색 환경광 + 손전등 스포트라이트
    GLfloat lightPos[] = { playerX + 5.0f, getFloorY() + 2.5f,
        playerZ + 5.0f, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    setupLighting(eyeY);

    if (overheadAscentView) {
        // 지상 장면도 기존 게임의 전체 밝기와 조명 설정을 그대로 사용한다.
        // 섬과 야자수에만 별도의 은은한 발광 재질을 적용해 초록색을 살린다.
        glDisable(GL_FOG);
        drawMaze(true);
        drawWaterParticles();
        const float surfaceY = getFloorY() + 13.0f;

        // 수면은 잠수정이 도달할 때까지 보이고, 수면 위로 올라온 뒤에는 아래쪽에 남는다.
        drawOceanSurface(subCenterX, surfaceY, subCenterZ, 24.0f, ascentEase);

        // 수면 통과 시 물보라가 바깥으로 퍼진다.
        float splashProgress = (submarineRise - 11.5f) / 5.0f;
        if (splashProgress >= 0.0f && splashProgress <= 1.0f)
            drawSurfaceSplash(subCenterX, surfaceY, subCenterZ, splashProgress);

        // 수면 위로 올라오면 바다, 작은 섬, 햇빛과 구름이 있는 밝은 외부 풍경으로 전환.
        if (skyBlend > 0.01f) {
            drawOpenSkySun(subCenterX + 5.0f, surfaceY + 18.0f,
                subCenterZ - 15.0f, skyBlend);
            drawOpenOceanIslandScene(subCenterX, surfaceY, subCenterZ, skyBlend);
        }

        // 잠수정 모델 자체가 수면 높이(+13)를 지나 최종적으로 수면 위(+23)까지 상승한다.
        drawRescueSubmarine(subCenterX - CELL * 0.5f,
            getFloorY() + submarineRise, subCenterZ - CELL * 0.5f, true);
        drawSubmarineBubbles(subCenterX, submarineY, subCenterZ);
        glEnable(GL_FOG);
    }
    else {
        drawMaze();
        drawWaterParticles();
        if (currentFloor == 2)
            drawNPC(npcX, getFloorY(), npcZ);
        deckHull::drawWindowLight(false);
    }

    // 보물을 획득한 순간에만 금빛 후광과 파티클이 나타난다.
    drawTreasureEffects();

    // 안개는 3D 월드에만 적용하고 HUD/미니맵에는 적용하지 않는다.
    glDisable(GL_FOG);
    drawHUD();
    // 탑승 후 상승 중에는 미니맵만 표시한다.
    // 클리어 메시지가 나타나면 미니맵도 숨겨 엔딩 패널만 남긴다.
    if (!gameWon) drawMiniMap();
    glEnable(GL_FOG);
    glutSwapBuffers();
}

// ------------------------------------------------------------
// 창 크기 변경
// ------------------------------------------------------------
void reshape(int width, int height)
{
    if (height == 0) height = 1;
    windowWidth = width;
    windowHeight = height;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(70.0, (double)width / (double)height, 0.1, 180.0);
    glMatrixMode(GL_MODELVIEW);
}

// ------------------------------------------------------------
// 입력 처리
// ------------------------------------------------------------
void restartGame()
{
    currentFloor = 1;
    audio::enterDeck(1);
    missionIntroStartTime = getElapsedSeconds();
    tabMissionHeld = false;
    submarineBoarded = false;
    submarineBoardingStartTime = -1.0f;
    playerX = 3.0f;
    playerZ = 3.0f;
    playerAngle = 0.0f;
    cameraPitch = 0.0f;
    playerJumpHeight = 0.0f;
    playerJumpVelocity = 0.0f;
    stairHop = false;
    playerStairHeight = 0.0f;
    stairWalkPhase = 0.0f;
    jumpKeyWasDown = false;
    treasureCount = 0;
    for (int i = 0; i < TREASURE_PARTICLE_COUNT; ++i)
        treasureParticles[i].active = false;
    treasureBurstStart = -1000.0f;
    treasureCollected[0] = treasureCollected[1] = treasureCollected[2] = false;
    stairUnlocked = false;
    flashlightOn = false;
    gameWon = gameLost = false;
    keyW = keyA = keyS = keyD = false;
    npcX = NPC_SPAWN_X;
    npcZ = NPC_SPAWN_Z;
    npcHunting = false;
    npcWalkTime = 0.0f;
    npcFacingAngle = 180.0f;
    oxygenDepleted = false;
    oxygenStartTime = getElapsedSeconds();
    ignoreNextMouseMove = true;
    lastMovementTime = glutGet(GLUT_ELAPSED_TIME);
    setMessage("Find all 3 treasures in the cargo deck.");
}

void keyboard(unsigned char key, int, int)
{
    if (key == 9) { tabMissionHeld = true; glutPostRedisplay(); return; } // TAB: 미션 목표 임시 표시
    switch (key) {
    case 'w': case 'W': keyW = true; break;
    case 's': case 'S': keyS = true; break;
    case 'a': case 'A': keyA = true; break;
    case 'd': case 'D': keyD = true; break;
    case 'f': case 'F':
        flashlightOn = !flashlightOn;
        setMessage(flashlightOn ? "Flashlight ON." : "Flashlight OFF.");
        break;
    case 'e': case 'E': interact(); break;
    case 't': case 'T':
        if (!gameWon && !gameLost && !submarineBoarded) {
            // 테스트/시연용 순간이동: 각 층의 목표 지점 바로 앞에 배치한다.
            keyW = keyA = keyS = keyD = false;
            playerJumpHeight = 0.0f;
            playerJumpVelocity = 0.0f;
            stairHop = false;
            playerStairHeight = 0.0f;
            stairWalkPhase = 0.0f;
            cameraPitch = 0.0f;
            if (currentFloor == 1) {
                float stairX, stairZ;
                getStairOrigin(stairX, stairZ);
                // 계단 하단 서쪽의 통로에서 계단을 향해 바라보도록 설정.
                playerX = stairX - 5.8f;
                playerZ = stairZ;
                playerAngle = PI * 0.5f;
                setMessage(stairUnlocked
                    ? "TELEPORTED: Tap SPACE to hop up the stairs."
                    : "TELEPORTED: Staircase ahead. Find all 3 treasures to unlock it.");
            }
            else if (!npcHunting) {
                // Even the demonstration shortcut stages a real encounter before boarding.
                playerX = NPC_SPAWN_X - 2.0f * CELL;
                playerZ = NPC_SPAWN_Z;
                playerAngle = PI * 0.5f;
                updateNPC(0.0f);
                setMessage("TELEPORTED: Angler ahead! Dash away and find the rescue submarine.");
            }
            else {
                playerX = RESCUE_SUB_X;
                playerZ = RESCUE_SUB_Z - 1.2f;
                playerAngle = 0.f;
                setMessage("TELEPORTED: Rescue submarine ahead. Press E to board.");
            }
            ignoreNextMouseMove = true;
            glutWarpPointer(windowWidth / 2, windowHeight / 2);
        }
        break;
    case 32: // SPACE: 점프 / 계단 한 단 오르기
        if (!jumpKeyWasDown && !gameWon && !gameLost && playerJumpHeight <= 0.001f) {
            float stairX, stairZ;
            getStairOrigin(stairX, stairZ);
            const float firstStepX = stairX + STAIR_START_OFFSET;
            const float landingX = stairX + STAIR_LANDING_OFFSET;
            const bool atFoot = playerX >= firstStepX - CELL && playerX <= firstStepX &&
                fabsf(playerZ - stairZ) <= STAIR_WIDTH * 0.5f + PLAYER_RADIUS;
            const bool onSteps = playerX >= firstStepX && playerX <= landingX + 1.55f &&
                fabsf(playerZ - stairZ) <= STAIR_WIDTH * 0.5f;
            stairHop = currentFloor == 1 && stairUnlocked && (atFoot || onSteps);
            if (stairHop) {
                stairHopTargetX = fmaxf(playerX, fminf(playerX + 4 * STAIR_RUN, landingX + 0.10f));
            }
            playerJumpVelocity = JUMP_SPEED;
            jumpKeyWasDown = true;
        }
        break;
    case 'p': case 'P':
        // 관리자용 스테이지 이동: 보물 수집 및 계단 잠금 조건을 건너뛰고 2층으로 이동
        if (currentFloor == 1) {
            stairUnlocked = true;
            enterSecondFloor();
        }
        else {
            setMessage("Already on Deck 2.");
        }
        break;
    case 'r': case 'R': restartGame(); break;
    case 27: std::exit(0); break;
    }
    glutPostRedisplay();
}

void keyboardUp(unsigned char key, int, int)
{
    if (key == 9) { tabMissionHeld = false; glutPostRedisplay(); return; }
    switch (key) {
    case 'w': case 'W': keyW = false; break;
    case 's': case 'S': keyS = false; break;
    case 'a': case 'A': keyA = false; break;
    case 'd': case 'D': keyD = false; break;
    case 32: jumpKeyWasDown = false; break;
    }
}

void updateMovement()
{
    int now = glutGet(GLUT_ELAPSED_TIME);
    if (lastMovementTime == 0) lastMovementTime = now;
    float dt = (now - lastMovementTime) / 1000.0f;
    lastMovementTime = now;
    if (dt > 0.05f) dt = 0.05f;
    if (dt < 0.0f) dt = 0.0f;
    audio::updateChase(dt);
    updateTreasureParticles(dt);
    updateWaterParticles(dt);

    // 잠수정 내부 시점 전환 후 상승 연출까지 보여준 다음 클리어 처리한다.
    if (submarineBoarded) {
        if (getElapsedSeconds() - submarineBoardingStartTime >= 9.2f) {
            gameWon = true;
            setMessage("RESCUE SUBMARINE DEPARTED. YOU ESCAPED THE TITANIC!");
        }
        glutPostRedisplay();
        return; // 탑승 중에는 플레이어와 추격 NPC의 이동을 정지
    }

    // 산소가 모두 소진되면 괴물에게 잡힌 것과 동일하게 즉시 게임 오버 처리한다.
    if (!gameWon && !gameLost && getOxygenRemainingSeconds() <= 0.0f) {
        oxygenDepleted = true;
        gameLost = true;
        keyW = keyA = keyS = keyD = false;
        setMessage("OUT OF OXYGEN! Press R to try again.");
        glutPostRedisplay();
        return;
    }

    // 일반 점프 물리. 계단에서는 점프 없이 자동으로 경사를 따라 올라간다.
    if (playerJumpHeight > 0.0f || playerJumpVelocity > 0.0f) {
        const float descentGravity = 13.0f;
        float jumpGravity = (playerJumpVelocity > 0.0f) ? JUMP_ASCENT_GRAVITY : descentGravity;
        playerJumpHeight += playerJumpVelocity * dt;
        playerJumpVelocity -= jumpGravity * dt;
        if (playerJumpHeight < 0.0f) playerJumpHeight = 0.0f;
    }

    float forward = 0.0f, strafe = 0.0f;
    if (keyW) forward += 1.0f;
    if (keyS) forward -= 1.0f;
    if (keyD) strafe -= 1.0f;
    if (keyA) strafe += 1.0f;

    if (stairHop) {
        // Follow the treads uphill for this jump, even with SPACE alone.
        float stairX, stairZ;
        getStairOrigin(stairX, stairZ);
        const float stride = STAIR_HOP_SPEED * dt;
        const float dz = fmaxf(-stride, fminf(stride, stairZ - playerZ));
        if (canPlayerOccupy(playerX, playerZ + dz)) playerZ += dz;
        const float nextX = fminf(stairHopTargetX, playerX + stride);
        if (canPlayerOccupy(nextX, playerZ)) playerX = nextX;
        if (playerJumpHeight <= 0.0f && playerJumpVelocity <= 0.0f) stairHop = false;
    }
    else if (forward != 0.0f || strafe != 0.0f)
        movePlayer(forward, strafe, dt);

    if (currentFloor == 1) {
        const float targetStairHeight = getStairGroundHeight(playerX, playerZ);
        const float heightDiff = targetStairHeight - playerStairHeight;

        // 발판별 계단 높이를 따라가며 각 단의 높이 변화가 짧게 이어지도록 한다.
        // 계단에 진입하면 SPACE 없이도 발판 높이에 맞춰 플레이어가 올라간다.
        const float climbFollowSpeed = 5.2f;
        const float maxHeightChange = climbFollowSpeed * dt;
        if (heightDiff > maxHeightChange)
            playerStairHeight += maxHeightChange;
        else if (heightDiff < -maxHeightChange)
            playerStairHeight -= maxHeightChange;
        else
            playerStairHeight = targetStairHeight;

        if (playerStairHeight < 0.0f) playerStairHeight = 0.0f;
        if (playerStairHeight > FLOOR2_Y) playerStairHeight = FLOOR2_Y;

        // 계단 위에서 움직일 때만 아주 작은 보행 리듬을 준다.
        const bool moving = keyW || keyA || keyS || keyD;
        if (targetStairHeight > 0.02f && moving)
            stairWalkPhase += dt * ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 10.0f : 7.0f);
        else
            stairWalkPhase *= 0.90f;

        // 상단 랜딩에 도달하면 높이를 고정한 뒤 2층으로 전환한다.
        float stairX, stairZ;
        getStairOrigin(stairX, stairZ);
        const float topLandingX = stairX + STAIR_LANDING_OFFSET;
        if (stairUnlocked && !stairHop && playerStairHeight >= FLOOR2_Y - 0.035f &&
            targetStairHeight >= FLOOR2_Y - 0.01f &&
            playerX >= topLandingX && fabsf(playerZ - stairZ) <= STAIR_WIDTH * 0.5f - PLAYER_RADIUS) {
            enterSecondFloor();
        }
    }

    updateNPC(dt);
    glutPostRedisplay();
}

void mouseLook(int x, int y)
{
    if (submarineBoarded || gameWon || gameLost) return;
    int cx = windowWidth / 2, cy = windowHeight / 2;
    if (ignoreNextMouseMove) {
        ignoreNextMouseMove = false;
        glutWarpPointer(cx, cy);
        return;
    }
    int dx = x - cx, dy = y - cy;
    if (dx == 0 && dy == 0) return;

    playerAngle -= dx * mouseSensitivity;
    cameraPitch -= dy * mouseSensitivity;
    const float maxPitch = 1.10f;
    if (cameraPitch > maxPitch) cameraPitch = maxPitch;
    if (cameraPitch < -maxPitch) cameraPitch = -maxPitch;

    glutWarpPointer(cx, cy);
    glutPostRedisplay();
}

// ------------------------------------------------------------
// OpenGL 초기화 및 main
// ------------------------------------------------------------
void init()
{
    loadMazeTextures();
    deckHull::load(1);
    deckHull::load(2);
    startup::update("Treasure chests", 0.95f);
    abyss::chest = abyss::load(L"brass_chest");
    startup::update("Deck 2", 0.97f);
    abyss::angler = abyss::load(L"lantern_angler");
    glClearColor(0.0020f, 0.0025f, 0.0028f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);

    glEnable(GL_FOG);
    GLfloat fogColor[] = { 0.055f, 0.070f, 0.068f, 1.0f };
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogi(GL_FOG_MODE, GL_EXP2);
    glFogf(GL_FOG_DENSITY, 0.0061f);

    initializeWaterParticles();

    if (SOR_MODEL_FLOOR != 0) {
        // sor_model.obj를 실행 파일의 작업 폴더에서 읽는다.
        sorModelLoaded = readObjTriangles(L"sor_model.obj", sorTriangles);
        if (!sorModelLoaded) {
            // Visual Studio 프로젝트 폴더에서 실행하는 경우를 위한 상위 경로 탐색
            sorModelLoaded = readObjTriangles(L"../sor_model.obj", sorTriangles);
        }
        if (!sorModelLoaded) {
            printf("[SOR] sor_model.obj 파일을 찾지 못했습니다. 실행 폴더에 복사하세요.\\n");
        }
        else {
            printf("[SOR] OBJ 모델 로드 완료: %d triangles\\n", (int)sorTriangles.size());
        }
    }

    quadric = gluNewQuadric();
    gluQuadricNormals(quadric, GLU_SMOOTH);
    audio::initialize();
    audio::enterDeck(1);
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(windowWidth, windowHeight);
    glutInitWindowPosition(80, 50);
    glutCreateWindow("TITANIC : LOST SHIP - Underwater Escape");

    glutReshapeFunc(reshape);
    glutDisplayFunc(startup::display);
    startup::active = true;
    startup::update("Preparing decks", 0.f);
    init();
    startup::update("Ready", 1.f);
    startup::active = false;
    oxygenStartTime = getElapsedSeconds();
    lastMovementTime = glutGet(GLUT_ELAPSED_TIME);
    glutWarpPointer(windowWidth / 2, windowHeight / 2);

    glutDisplayFunc(display);
    glutPostRedisplay();
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutIdleFunc(updateMovement);
    glutSetCursor(GLUT_CURSOR_NONE);
    glutPassiveMotionFunc(mouseLook);
    glutMotionFunc(mouseLook);

    glutMainLoop();
    return 0;
}
