// Isolated Steamworks game-server capability probe. No user login, no public advertisement,
// no game process, and no modifications to the original Steam library.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <cwchar>
#include <cstring>
#include "../common/steam_types.h"

namespace {
template<class T> T Symbol(HMODULE dll, const char* name) {
    auto address = GetProcAddress(dll, name);
    if (!address) throw std::runtime_error(std::string("Missing export: ") + name);
    return reinterpret_cast<T>(address);
}
using Init = int (*)(uint32_t, uint16_t, uint16_t, int, const char*, const char*, char*);
using Accessor = void* (*)();
using Void = void (*)();
using Method = void (*)(void*);
using SetString = void (*)(void*, const char*);
using SetBool = void (*)(void*, bool);
using GetBool = bool (*)(void*);
using GetId = uint64_t (*)();
using GetPipe = int (*)();
struct Callback { int user; int id; unsigned char* data; int size; };
static_assert(sizeof(Callback) == 24);
using Frame = void (*)(int);
using Next = bool (*)(int, Callback*);
using Auth = int (*)(void*);
using AuthStatus = int (*)(void*, void*);
using Listen = uint32_t (*)(void*, int, int, const void*);
using Close = bool (*)(void*, uint32_t);
using Accept = int (*)(void*, uint32_t);
using CloseConnection = bool (*)(void*, uint32_t, int, const char*, bool);
struct Session {
    Void shutdown{};
    void* server{};
    Close close{};
    void* sockets{};
    uint32_t socket{};
    ~Session() {
        if (socket && close) close(sockets, socket);
        if (shutdown) shutdown();
    }
};
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || argc > 4) {
        std::fprintf(stderr, "Usage: dt_steam_probe.exe <absolute original steam_api64.dll path> [timeoutSeconds] [listenSeconds]\n");
        return 2;
    }
    unsigned long timeout = 45;
    if (argc >= 3) {
        wchar_t* end = nullptr;
        timeout = std::wcstoul(argv[2], &end, 10);
        if (!end || *end || timeout < 5 || timeout > 180) return 2;
    }
    unsigned long listenSeconds = 0;
    if (argc == 4) {
        wchar_t* end = nullptr;
        listenSeconds = std::wcstoul(argv[3], &end, 10);
        if (!end || *end || listenSeconds > 300) return 2;
    }
    // Override inherited app identifiers for this process only. No SteamAPI_Init/user session.
    if (!SetEnvironmentVariableW(L"SteamAppId", L"5275590") ||
        !SetEnvironmentVariableW(L"SteamGameId", L"5275590")) return 2;
    auto dll = LoadLibraryExW(argv[1], nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!dll) {
        std::fprintf(stderr, "LoadLibrary failed: %lu\n", GetLastError());
        return 3;
    }
    try {
        const auto init = Symbol<Init>(dll, "SteamInternal_GameServer_Init_V2");
        const auto shutdown = Symbol<Void>(dll, "SteamGameServer_Shutdown");
        const auto manual = Symbol<Void>(dll, "SteamAPI_ManualDispatch_Init");
        const auto getPipe = Symbol<GetPipe>(dll, "SteamGameServer_GetHSteamPipe");
        const auto frame = Symbol<Frame>(dll, "SteamAPI_ManualDispatch_RunFrame");
        const auto next = Symbol<Next>(dll, "SteamAPI_ManualDispatch_GetNextCallback");
        const auto release = Symbol<Frame>(dll, "SteamAPI_ManualDispatch_FreeLastCallback");
        const auto gsAccessor = Symbol<Accessor>(dll, "SteamAPI_SteamGameServer_v015");
        const auto sockAccessor = Symbol<Accessor>(dll, "SteamAPI_SteamGameServerNetworkingSockets_SteamAPI_v012");
        const auto product = Symbol<SetString>(dll, "SteamAPI_ISteamGameServer_SetProduct");
        const auto description = Symbol<SetString>(dll, "SteamAPI_ISteamGameServer_SetGameDescription");
        const auto moddir = Symbol<SetString>(dll, "SteamAPI_ISteamGameServer_SetModDir");
        const auto dedicated = Symbol<SetBool>(dll, "SteamAPI_ISteamGameServer_SetDedicatedServer");
        const auto advertise = Symbol<SetBool>(dll, "SteamAPI_ISteamGameServer_SetAdvertiseServerActive");
        const auto logon = Symbol<Method>(dll, "SteamAPI_ISteamGameServer_LogOnAnonymous");
        const auto online = Symbol<GetBool>(dll, "SteamAPI_ISteamGameServer_BLoggedOn");
        const auto identity = Symbol<GetId>(dll, "SteamGameServer_GetSteamID");
        const auto auth = Symbol<Auth>(dll, "SteamAPI_ISteamNetworkingSockets_InitAuthentication");
        const auto authStatus = Symbol<AuthStatus>(dll, "SteamAPI_ISteamNetworkingSockets_GetAuthenticationStatus");
        const auto listen = Symbol<Listen>(dll, "SteamAPI_ISteamNetworkingSockets_CreateListenSocketP2P");
        const auto close = Symbol<Close>(dll, "SteamAPI_ISteamNetworkingSockets_CloseListenSocket");
        const auto accept = Symbol<Accept>(dll, "SteamAPI_ISteamNetworkingSockets_AcceptConnection");
        const auto closeConn = Symbol<CloseConnection>(dll, "SteamAPI_ISteamNetworkingSockets_CloseConnection");
        char error[1024]{};
        // Modern SDK init ABI: check only interfaces used by this probe; no insecure fallback.
        const char versions[] = "SteamGameServer015\0SteamNetworkingSockets012\0\0";
        const int initialized = init(0, 0, 0, 2, "0.5.0", versions, error);
        std::printf("INIT result=%d detail=%s\n", initialized, error);
        if (initialized != 0) return 4;
        Session session;
        session.shutdown = shutdown;
        session.server = gsAccessor();
        session.sockets = sockAccessor();
        session.close = close;
        if (!session.server || !session.sockets) throw std::runtime_error("Null game server interface");
        manual();
        auto pipe = getPipe();
        if (!pipe) throw std::runtime_error("Null Steam game-server pipe");
        bool peerConnected = false;
        auto pump = [&] {
            frame(pipe);
            Callback cb{};
            while (next(pipe, &cb)) {
                if (cb.id == 101) std::puts("CALLBACK SteamServersConnected");
                if (cb.id == 102 || cb.id == 103) {
                    int result = 0;
                    if (cb.data && cb.size >= 4) std::memcpy(&result, cb.data, 4);
                    std::printf("CALLBACK %s result=%d\n", cb.id == 102 ? "SteamServerConnectFailure" : "SteamServersDisconnected", result);
                }
                using namespace dt::steam;
                if (cb.id == SteamNetConnectionStatusChangedCallback_t::k_iCallback && cb.data && cb.size >= int(sizeof(SteamNetConnectionStatusChangedCallback_t))) {
                    SteamNetConnectionStatusChangedCallback_t event{};
                    std::memcpy(&event, cb.data, sizeof event);
                    auto conn = event.m_hConn;
                    auto state = event.m_info.m_eState;
                    std::printf("PEER connection=%u state=%d reason=%d\n", conn, state, event.m_info.m_eEndReason);
                    if (state == k_ESteamNetworkingConnectionState_Connecting && event.m_info.m_hListenSocket == session.socket && session.socket) {
                        int result = accept(session.sockets, conn);
                        std::printf("PEER accept result=%d\n", result);
                        if (result != k_EResultOK) closeConn(session.sockets, conn, 1000, "Probe accept failed", false);
                    } else if (state == k_ESteamNetworkingConnectionState_Connected && event.m_info.m_hListenSocket == session.socket && session.socket) {
                        peerConnected = true;
                        std::puts("PEER CONNECTED: native Steam transport reached the probe. No gameplay protocol here.");
                        closeConn(session.sockets, conn, 1000, "Connectivity test only; no gameplay server", false);
                    } else if (state == k_ESteamNetworkingConnectionState_ClosedByPeer || state == k_ESteamNetworkingConnectionState_ProblemDetectedLocally) {
                        closeConn(session.sockets, conn, 0, nullptr, false);
                    }
                }
                release(pipe);
            }
            std::fflush(stdout);
        };
        product(session.server, "5275590");
        description(session.server, "Dirt Town capability probe");
        moddir(session.server, "dirttown");
        dedicated(session.server, true);
        advertise(session.server, false);
        logon(session.server);
        std::puts("ANONYMOUS logon requested; no user account, token or public advertisement.");
        std::fflush(stdout);
        auto start = GetTickCount64();
        while (!online(session.server) && GetTickCount64() - start < timeout * 1000ULL) {
            pump();
            Sleep(100);
        }
        if (!online(session.server)) {
            std::puts("ANONYMOUS timeout: no successful backend connection.");
            return 5;
        }
        auto id = identity();
        auto type = (id >> 52) & 0xFULL;
        std::printf("ANONYMOUS online steamid=%llu account_type=%llu\n",
                    static_cast<unsigned long long>(id), static_cast<unsigned long long>(type));
        if (!id || type != 4) {
            std::puts("Unexpected identity (expected anonymous game server account type 4).");
            return 6;
        }
        start = GetTickCount64();
        int state = auth(session.sockets);
        while (state != 100 && GetTickCount64() - start < timeout * 1000ULL) {
            pump();
            Sleep(250);
            state = authStatus(session.sockets, nullptr);
        }
        std::printf("NETWORK authentication availability=%d (100=current)\n", state);
        if (state != 100) return 7;
        session.socket = listen(session.sockets, 0, 0, nullptr);
        std::printf("P2P listen handle=%u\n", session.socket);
        if (!session.socket) return 8;
        std::puts("PASS: anonymous Steam login and authenticated P2P listen socket. No game join or lobby tested.");
        if (listenSeconds) {
            std::printf("WAITING %lu seconds: enter the current Steam ID %llu in the unmodified game's Join field.\n", listenSeconds, static_cast<unsigned long long>(id));
            std::fflush(stdout);
            start = GetTickCount64();
            while (!peerConnected && GetTickCount64() - start < listenSeconds * 1000ULL) {
                pump();
                Sleep(50);
            }
            std::puts(peerConnected ? "PASS: native peer transport connected." : "INCONCLUSIVE: no native peer reached the probe.");
            if (!peerConnected) return 9;
            for (int i = 0; i < 10; ++i) { pump(); Sleep(50); }
        }
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 3;
    }
}
