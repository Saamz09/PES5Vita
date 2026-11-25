/* Réseau (ws2_32, iphlpapi) vu par le code traduit.
 *
 * ws2_32 est importé par numéro (ordinal) : host_ws2_ordinal_name donne le nom.
 * Les fonctions de socket sont relayées telles quelles (les sockets sont des entiers,
 * les structures sockaddr/fd_set/timeval ont la même disposition en 32 bits).
 * Ce qui renverrait des pointeurs de l'hôte (résolution DNS) ou décrirait les
 * cartes réseau répond « indisponible » : le jeu reste hors ligne pendant les essais. */
#include "host.h"

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>

#define S(p) ((char *)G2H_OR_NULL(p))
#define SK(n) ((SOCKET)ARG(n))

const char *host_ws2_ordinal_name(uint32_t ord) {
    switch (ord) {
    case 1: return "accept"; case 2: return "bind"; case 3: return "closesocket"; case 4: return "connect";
    case 5: return "getpeername"; case 6: return "getsockname"; case 7: return "getsockopt";
    case 8: return "htonl"; case 9: return "htons"; case 10: return "ioctlsocket"; case 11: return "inet_addr";
    case 12: return "inet_ntoa"; case 13: return "listen"; case 14: return "ntohl"; case 15: return "ntohs";
    case 16: return "recv"; case 17: return "recvfrom"; case 18: return "select"; case 19: return "send";
    case 20: return "sendto"; case 21: return "setsockopt"; case 22: return "shutdown"; case 23: return "socket";
    case 51: return "gethostbyaddr"; case 52: return "gethostbyname"; case 57: return "gethostname";
    case 101: return "WSAAsyncSelect"; case 103: return "WSAAsyncGetHostByName";
    case 108: return "WSACancelAsyncRequest"; case 111: return "WSAGetLastError"; case 112: return "WSASetLastError";
    case 115: return "WSAStartup"; case 116: return "WSACleanup"; case 151: return "__WSAFDIsSet";
    default: return NULL;
    }
}

static void w_WSAStartup(void) {
    uint32_t r = (uint32_t)WSAStartup((WORD)ARG(0), (LPWSADATA)G2H(ARG(1)));
    MEM32(ARG(1) + 396) = 0;   /* lpVendorInfo : pointeur hôte, effacé */
    host_log("  WSAStartup(version 0x%X) -> %u", ARG(0), r);
    STDCALL_RET(2, r);
}
static void w_WSACleanup(void) { STDCALL_RET(0, WSACleanup()); }
static void w_WSAGetLastError(void) { STDCALL_RET(0, WSAGetLastError()); }
static void w_socket(void) { STDCALL_RET(3, (uint32_t)socket((int)ARG(0), (int)ARG(1), (int)ARG(2))); }
static void w_closesocket(void) { STDCALL_RET(1, closesocket(SK(0))); }
static void w_bind(void) { STDCALL_RET(3, bind(SK(0), (const struct sockaddr *)G2H(ARG(1)), (int)ARG(2))); }
static void w_connect(void) { STDCALL_RET(3, connect(SK(0), (const struct sockaddr *)G2H(ARG(1)), (int)ARG(2))); }
static void w_getsockname(void) {
    STDCALL_RET(3, getsockname(SK(0), (struct sockaddr *)G2H(ARG(1)), (int *)G2H(ARG(2))));
}
static void w_ioctlsocket(void) { STDCALL_RET(3, ioctlsocket(SK(0), (long)ARG(1), (u_long *)G2H(ARG(2)))); }
static void w_setsockopt(void) {
    STDCALL_RET(5, setsockopt(SK(0), (int)ARG(1), (int)ARG(2), S(ARG(3)), (int)ARG(4)));
}
static void w_recv(void) { STDCALL_RET(4, recv(SK(0), S(ARG(1)), (int)ARG(2), (int)ARG(3))); }
static void w_send(void) { STDCALL_RET(4, send(SK(0), S(ARG(1)), (int)ARG(2), (int)ARG(3))); }
static void w_recvfrom(void) {
    STDCALL_RET(6, recvfrom(SK(0), S(ARG(1)), (int)ARG(2), (int)ARG(3), (struct sockaddr *)G2H_OR_NULL(ARG(4)),
                            (int *)G2H_OR_NULL(ARG(5))));
}
static void w_sendto(void) {
    STDCALL_RET(6, sendto(SK(0), S(ARG(1)), (int)ARG(2), (int)ARG(3), (const struct sockaddr *)G2H_OR_NULL(ARG(4)),
                          (int)ARG(5)));
}
static void w_select(void) {
    STDCALL_RET(5, select((int)ARG(0), (fd_set *)G2H_OR_NULL(ARG(1)), (fd_set *)G2H_OR_NULL(ARG(2)),
                          (fd_set *)G2H_OR_NULL(ARG(3)), (const struct timeval *)G2H_OR_NULL(ARG(4))));
}
static void w___WSAFDIsSet(void) { STDCALL_RET(2, __WSAFDIsSet(SK(0), (fd_set *)G2H(ARG(1)))); }
static void w_htonl(void) { STDCALL_RET(1, htonl(ARG(0))); }
static void w_htons(void) { STDCALL_RET(1, htons((u_short)ARG(0))); }
static void w_ntohs(void) { STDCALL_RET(1, ntohs((u_short)ARG(0))); }
static void w_inet_addr(void) { STDCALL_RET(1, inet_addr(S(ARG(0)))); }
static uint32_t s_ntoa_buf;
static void w_inet_ntoa(void) {
    struct in_addr a;
    a.s_addr = ARG(0);
    if (!s_ntoa_buf) s_ntoa_buf = host_alloc(32, 1);
    snprintf((char *)G2H(s_ntoa_buf), 32, "%s", inet_ntoa(a));
    STDCALL_RET(1, s_ntoa_buf);
}
static void w_gethostname(void) { STDCALL_RET(2, gethostname(S(ARG(0)), (int)ARG(1))); }
static void w_gethostbyname(void) {
    host_log("  gethostbyname(\"%s\") -> indisponible (hors ligne)", ARG(0) ? S(ARG(0)) : "");
    WSASetLastError(WSAHOST_NOT_FOUND);
    STDCALL_RET(1, 0);
}
static void w_WSAAsyncGetHostByName(void) {
    host_log("  WSAAsyncGetHostByName(\"%s\") -> indisponible (hors ligne)", ARG(2) ? S(ARG(2)) : "");
    STDCALL_RET(5, 0);
}

/* iphlpapi : aucune carte réseau décrite. */
static void w_GetAdaptersInfo(void) { STDCALL_RET(2, ERROR_NO_DATA); }
static void w_GetNetworkParams(void) { STDCALL_RET(2, ERROR_NOT_SUPPORTED); }
static void w_GetIpAddrTable(void) { STDCALL_RET(3, ERROR_NOT_SUPPORTED); }
static void w_GetIpForwardTable(void) { STDCALL_RET(3, ERROR_NOT_SUPPORTED); }
static void w_GetBestRoute(void) { STDCALL_RET(3, ERROR_NOT_SUPPORTED); }
static void w_SetIpForwardEntry(void) { STDCALL_RET(1, ERROR_NOT_SUPPORTED); }

#define E(n) { #n, w_##n }
const HostShim host_net_shims[] = {
    E(WSAStartup), E(WSACleanup), E(WSAGetLastError), E(socket), E(closesocket), E(bind), E(connect),
    E(getsockname), E(ioctlsocket), E(setsockopt), E(recv), E(send), E(recvfrom), E(sendto), E(select),
    E(__WSAFDIsSet), E(htonl), E(htons), E(ntohs), E(inet_addr), E(inet_ntoa), E(gethostname),
    E(gethostbyname), E(WSAAsyncGetHostByName),
    E(GetAdaptersInfo), E(GetNetworkParams), E(GetIpAddrTable), E(GetIpForwardTable), E(GetBestRoute),
    E(SetIpForwardEntry),
};
#undef E
const size_t host_net_shim_count = sizeof host_net_shims / sizeof host_net_shims[0];
