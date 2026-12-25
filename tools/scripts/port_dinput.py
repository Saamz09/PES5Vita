import re
s = open("runtime/pc/host_dinput8.c", encoding="utf-8").read()

def rep(old, new, count=1):
    global s
    assert old in s, old[:70]
    s = s.replace(old, new, count)

rep('#include "host.h"\n#include "host_pad.h"\n\n#define WIN32_LEAN_AND_MEAN\n#include <windows.h>\n',
    '#include "host_port.h"\n#include "host_pad.h"\n\n#include <strings.h>\n')
rep('static volatile LONG s_n_state, s_n_data, s_n_acquire, s_n_poll;',
    'static volatile int32_t s_n_state, s_n_data, s_n_acquire, s_n_poll;\n#define InterlockedIncrement(p) __atomic_add_fetch((p), 1, __ATOMIC_SEQ_CST)')
# premier plan
i = s.index('static int game_has_focus(void) {')
j = s.index('}', i) + 1
s = s[:i] + 'static int game_has_focus(void) { return host_os_has_focus(); }' + s[j:]
rep('''        LONG lp = (LONG)(((dik & 0x7Fu) << 16) | (dik >= 0x80 ? (1u << 24) : 0u));
''', '')
rep('''        if (GetKeyNameTextA(lp, name, sizeof name) <= 0) snprintf(name, sizeof name, "Touche 0x%02X", dik);''',
    '''        host_os_key_name(dik, name, sizeof name);''')
rep('_stricmp(', 'strcasecmp(')
rep('GetCurrentThreadId()', 'host_os_thread_id()')
rep('''            UINT vk = MapVirtualKeyA(scan, MAPVK_VSC_TO_VK_EX);
            if (vk && (GetAsyncKeyState((int)vk) & 0x8000)) out[dik] = 0x80;''',
    '''            (void)scan;
            if (host_os_key_down(dik)) out[dik] = 0x80;''')
rep('''        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) out[12] = 0x80;
        if (GetAsyncKeyState(VK_RBUTTON) & 0x8000) out[13] = 0x80;
        if (GetAsyncKeyState(VK_MBUTTON) & 0x8000) out[14] = 0x80;''',
    '''        /* pas de souris dans la couche portable */''')
rep('const HostShim host_dinput8_shims[] = { {"DirectInput8Create", w_DirectInput8Create} };\nconst size_t host_dinput8_shim_count = 1;',
    'const HostShim host_port_dinput8_shims[] = { {"DirectInput8Create", w_DirectInput8Create} };\nconst size_t host_port_dinput8_shim_count = 1;')
head = '''/* DirectInput 8 de la couche portable : copie de runtime/pc/host_dinput8.c où les accès
 * au système passent par host_os.h (clavier, premier plan) ; les manettes passent par
 * host_pad.h (XInput sur PC, sceCtrl sur la Vita). Généré par tools/scripts/port_dinput.py
 * — modifier la version PC puis relancer le script. */
'''
s = head + s
s = s.replace('UINT scan', 'uint32_t scan')
open("runtime/port/host_port_dinput8.c", "w", encoding="utf-8", newline="\n").write(s)
print("host_port_dinput8.c écrit")
