#include <iostream>
#include <Windows.h>
#include <vector>
#include <TlHelp32.h>

using namespace std;

struct Entity {
    unsigned int baseAddr = 0;
    int team = 0;
    int health = 0;
    int ammo = 0;
    float position[3] = { 0 }; // 3D position [X, Y, Z]
    char name[20] = { 0 };
};

const uintptr_t uint_EntityPlayer_Base = 0x00191FCC;
const uintptr_t uint_Player_Base = 0x0017E0A8;
const unsigned int ent_count_address = 0x18AC0C; 
const unsigned int health_offset = 0xEC;
const unsigned int position_start = 0x28;
const unsigned int name_offset_start = 0x204;
const unsigned int ammo_offset = 0x140;
const unsigned int team_offset = 0x30C;

uintptr_t pid = 0;
uintptr_t ac_base = 0;
HANDLE hprocess = 0;
vector<Entity> entities;

DWORD GetProcessIdByName(const wchar_t* processName) {
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (Process32First(snapshot, &entry)) {
        while (Process32Next(snapshot, &entry)) {
            if (!wcscmp(entry.szExeFile, processName)) {
                CloseHandle(snapshot);
                return entry.th32ProcessID;
            }
        }
    }
    CloseHandle(snapshot);
    return 0;
}

uintptr_t GetModuleBaseAddress(DWORD pid, const wchar_t* moduleName) {
    uintptr_t base = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);

    MODULEENTRY32 modEntry;
    modEntry.dwSize = sizeof(MODULEENTRY32);

    if (Module32First(snapshot, &modEntry)) {
        do {
            if (!wcscmp(modEntry.szModule, moduleName)) {
                base = (uintptr_t)modEntry.modBaseAddr;
                break;
            }
        } while (Module32Next(snapshot, &modEntry));
    }

    CloseHandle(snapshot);
    return base;
}

int NumEntities() {
    int num_entity = 0;
    ReadProcessMemory(hprocess, (LPCVOID)(ac_base + ent_count_address), &num_entity, sizeof(num_entity), nullptr);
    return num_entity - 1; // Exclude local player count
}

void ScanEntityList() {
    entities.clear();
    int count = NumEntities();

    // Step 1: Read the base pointer to the Entity List array
    uintptr_t entityListAddr = 0;
    ReadProcessMemory(hprocess, (LPCVOID)(ac_base + uint_EntityPlayer_Base), &entityListAddr, sizeof(entityListAddr), nullptr);

    if (!entityListAddr) return;

    // Step 2: Loop through enemies (start offset at index i+1)
    for (int i = 0; i < count; i++) {
        Entity tempEntity;

        uintptr_t currentEntityPtrLocation = entityListAddr + (i * 0x4);
        ReadProcessMemory(hprocess, (LPCVOID)currentEntityPtrLocation, &tempEntity.baseAddr, sizeof(tempEntity.baseAddr), nullptr);

        ReadProcessMemory(hprocess, (LPCVOID)(tempEntity.baseAddr + health_offset), &tempEntity.health, sizeof(tempEntity.health), nullptr);
        ReadProcessMemory(hprocess, (LPCVOID)(tempEntity.baseAddr + ammo_offset), &tempEntity.ammo, sizeof(tempEntity.ammo), nullptr);
        ReadProcessMemory(hprocess, (LPCVOID)(tempEntity.baseAddr + team_offset), &tempEntity.team, sizeof(tempEntity.team), nullptr);
        ReadProcessMemory(hprocess, (LPCVOID)(tempEntity.baseAddr + position_start), tempEntity.position, sizeof(tempEntity.position), nullptr);

        entities.push_back(tempEntity);
    }
}
void ScanPlayer() {
    entities.pop_back();
    Entity Player;
    // Step 1: Read the base pointer to the Entity List array
    uintptr_t playerAddr = 0;
    ReadProcessMemory(hprocess, (LPCVOID)(ac_base + uint_Player_Base), &playerAddr, sizeof(playerAddr), nullptr);

    ReadProcessMemory(hprocess, (LPCVOID)playerAddr, &Player.baseAddr, sizeof(Player.baseAddr), nullptr);

    ReadProcessMemory(hprocess, (LPCVOID)(Player.baseAddr + health_offset), &Player.health, sizeof(Player.health), nullptr);
    ReadProcessMemory(hprocess, (LPCVOID)(Player.baseAddr + ammo_offset), &Player.ammo, sizeof(Player.ammo), nullptr);
    ReadProcessMemory(hprocess, (LPCVOID)(Player.baseAddr + team_offset), &Player.team, sizeof(Player.team), nullptr);
    ReadProcessMemory(hprocess, (LPCVOID)(Player.baseAddr + position_start), Player.position, sizeof(Player.position), nullptr);

    entities.push_back(Player);
}

void DebugEntityList() {
    system("CLS");
    cout << "-----------Entity List---------------" << endl << "-----------Press F6 to exit-----------" << endl;
    for (size_t i = 0; i < entities.size(); i++) {
        cout << "--------Player " << i + 1 << "--------" << endl;
        cout << "Health: " << entities[i].health << endl;
        cout << "Ammo: " << entities[i].ammo << endl;
        cout << "Team: " << entities[i].team << endl;
        for (size_t j = 0; j < 3; j++) {
            switch (j) {
            case 0:
                cout << "X:" << entities[i].position[j]<< endl;
                break;
            case 1:
                cout << "Y:"<< entities[i].position[j] << endl;
                break;
            case 2:
                cout << "Z:"<< entities[i].position[j] << endl;
                break;
            }
        }
        cout << endl;
    }
}

int main() {
    pid = GetProcessIdByName(L"ac_client.exe");
    if (!pid) {
        cout << "Process not found get rekt";
        return 0;
    }
    ac_base = GetModuleBaseAddress(pid, L"ac_client.exe");
    if (!ac_base) {
        cout << "ac_base not found get rekt";
        return 0;
    }
    hprocess = OpenProcess(PROCESS_ALL_ACCESS, NULL, pid);
    if (!hprocess) {
        cout << "hprocess not found get rekt";
        return 0;
    }

    while (!GetAsyncKeyState(VK_F6)) {
        ScanEntityList();
        ScanPlayer();
        DebugEntityList();
        Sleep(100);
    }
}