#include <iostream>
#include <Windows.h>
#include <sstream>
#include <math.h>
#include <vector>
#include <algorithm>
#include <TlHelp32.h>
#include <iomanip>

using namespace std;

struct Entity {
    unsigned int baseAddr = 0;
    int team = 0;
    int health = 0;
    int ammo = 0;
    float position[3] = { 0 }; // 3D position [X, Y, Z]
    char name[20] = { 0 };
};

struct Player {
    uintptr_t LocalPlayerPointer;
    int i_gamestate;
    int i_team;
    int i_health;
    float f_position[3]; // 3D position [X, Y, Z]
    char c_name[20];
};

const float PI = 3.14159265358979323846f;
bool b_debugEnabled = false;
uintptr_t pid = 0;
uintptr_t ac_base = 0;
HANDLE hprocess = 0;
int i_NumberOfEntities = 0;

const uintptr_t uint_Player_Base = 0x0017E0A8;
const uintptr_t uint_EntityPlayer_Base = 0x00191FCC;
const uintptr_t uint_EntityLoopDistance = 0x4;
const uintptr_t uint_PlayerCount = 0x0018AC0C;
const uintptr_t uint_GameState = 0x18ABF8;
const uintptr_t uint_Rotation = 0x34;
const uintptr_t uint_Name = 0x205;
const uintptr_t ent_count_address = 0x18AC0C;
const uintptr_t health_offset = 0xEC;
const uintptr_t position_start = 0x28;
const uintptr_t name_offset_start = 0x204;
const uintptr_t ammo_offset = 0x140;
const uintptr_t team_offset = 0x30C;

vector<Entity> entities;
Player player;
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
    return 0; // Fixed: default return if process not found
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
string coutName(char name[]) {
    string parsed;
    for (int i = 0; i < 20; i++){
        if (name[i] != 0) parsed += name[i];
    }
    return parsed;
}

int NumEntities() {
    int num_entity = 0;
    ReadProcessMemory(hprocess, (LPCVOID)(ac_base + ent_count_address), &num_entity, sizeof(num_entity), nullptr);
    return num_entity - 1; // Exclude local player count
}
void CoutEntityList() {
    for (size_t i = 0; i < entities.size(); i++) {
        cout << "Player " << i + 1<<"|Name: " << coutName(entities[i].name) << "|Health: " << entities[i].health << "|Ammo: " << entities[i].ammo << "|Team: " << entities[i].team << endl;
        for (size_t j = 0; j < 3; j++) {
            switch (j) {
            case 0:
                cout << "X:" << entities[i].position[j] << " ";
                break;
            case 1:
                cout << "Y:" << entities[i].position[j] << " ";
                break;
            case 2:
                cout << "Z:" << entities[i].position[j] << " ";
                break;
            }
        }
        cout << endl;
    }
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
        ReadProcessMemory(hprocess, (LPCVOID)(tempEntity.baseAddr + name_offset_start), tempEntity.name, sizeof(tempEntity.name), nullptr);

        entities.push_back(tempEntity);
    }
}

void ScanPlayer() {
    ReadProcessMemory(hprocess, (LPCVOID)(ac_base + uint_Player_Base), &player.LocalPlayerPointer, sizeof(player.LocalPlayerPointer), 0);

    // Safety check: ensure pointer is valid before dereferencing offsets
    if (!player.LocalPlayerPointer) return;

    // Read player member variables
    ReadProcessMemory(hprocess, (LPCVOID)(player.LocalPlayerPointer + team_offset), &player.i_team, sizeof(player.i_team), 0);
    ReadProcessMemory(hprocess, (LPCVOID)(player.LocalPlayerPointer + health_offset), &player.i_health, sizeof(player.i_health), 0);
    ReadProcessMemory(hprocess, (LPCVOID)(player.LocalPlayerPointer + position_start), &player.f_position, sizeof(player.f_position), 0);
    ReadProcessMemory(hprocess, (LPCVOID)(player.LocalPlayerPointer + uint_Name), &player.c_name, sizeof(player.c_name), 0);

    // Read global state variables
    ReadProcessMemory(hprocess, (LPCVOID)(ac_base + uint_PlayerCount), &i_NumberOfEntities, sizeof(i_NumberOfEntities), 0);
    --i_NumberOfEntities;

    //ReadProcessMemory(hprocess, (LPCVOID)(ac_base + uint_GameState), &i_gamestate, sizeof(i_gamestate), 0);
}

vector<float> GetNearestEntity() {
    vector<float> enemy_position(3);
    float deltax1, deltay1, deltaz1, hypo1, deltax2, deltay2, deltaz2, hypo2;
    float lowesthypo = 191111;
    
    for (int i = 0; i < entities.size()-1; i++){
        if (entities[i].health > 0 && entities[i].team!=player.i_team) {
            deltax1 = player.f_position[0] - entities[i].position[0];
            deltay1 = player.f_position[1] - entities[i].position[1];
            deltaz1 = player.f_position[2] - entities[i].position[2];
            hypo1 = sqrt(deltax1 * deltax1 + deltay1 * deltay1 + deltaz1 * deltaz1);
            if (entities[i + 1].health > 0 && entities[i].team != player.i_team) {
                deltax2 = player.f_position[0] - entities[i + 1].position[0];
                deltay2 = player.f_position[1] - entities[i + 1].position[1];
                deltaz2 = player.f_position[2] - entities[i + 1].position[2];
                hypo2 = sqrt(deltax2 * deltax2 + deltay2 * deltay2 + deltaz2 * deltaz2);
            }
            else {
                hypo2 = 99999999;
            }
            if (entities[i + 1].health > 0 && entities[i+1].team != player.i_team) {
                if (hypo1 <= hypo2 && hypo1 <= lowesthypo) {
                    enemy_position[0] = entities[i].position[0];
                    enemy_position[1] = entities[i].position[1];
                    enemy_position[2] = entities[i].position[2];
                    lowesthypo = hypo1;
                    cout << "Chosen entity coordinates, X:" << enemy_position[0] << " |Y:" << enemy_position[1] << " |Z:" << enemy_position[2] << endl;
                }
                if (hypo2 <= hypo1 && hypo2 <= lowesthypo) {
                    enemy_position[0] = entities[i + 1].position[0];
                    enemy_position[1] = entities[i + 1].position[1];
                    enemy_position[2] = entities[i + 1].position[2];
                    lowesthypo = hypo2;
                    cout << "Chosen entity coordinates, X:" << enemy_position[0] << " |Y:" << enemy_position[1] << " |Z:" << enemy_position[2] << endl;
                }
            }
            
        }
    }
    return enemy_position;
}

/*
* vector<float> GetNearestEntityCamera() {
    vector<float> enemy_position(3);
    float deltayaw1, deltapitch1;
    float lowesthypo = 191111;
   
}
*/

void DebugCalculateAngle(){
   ScanPlayer();
   ScanEntityList();
   vector<float> Enemy(3);
   Enemy = GetNearestEntity();
   if (Enemy[0] > 0 && Enemy[1] > 0) {
        float Angles[2] = { 0, 0 };

        float f_DeltaX = (Enemy[0] - player.f_position[0]);
        float f_DeltaY = (Enemy[1] - player.f_position[1]);
        float f_DeltaZ = (Enemy[2] - player.f_position[2]);

        float f_Hypotenuse = sqrt(f_DeltaX * f_DeltaX + f_DeltaY * f_DeltaY + f_DeltaZ * f_DeltaZ);

        Angles[0] = (atan2f(f_DeltaY, f_DeltaX));
        Angles[0] *= (180.0f / PI); // Fixed: explicit float literal
        Angles[0] += 90.0f;

        Angles[1] = (asinf(f_DeltaZ / f_Hypotenuse));
        Angles[1] *= (180.0f / PI); // Fixed: explicit float literal
        system("CLS");


        //CoutEntityList();
        Angles[1] += 0.5;
        WriteProcessMemory(hprocess, (BYTE*)(player.LocalPlayerPointer + uint_Rotation), &Angles, sizeof(Angles), 0);
    }
}

int main() {
    pid = GetProcessIdByName(L"ac_client.exe");
    ac_base = GetModuleBaseAddress(pid, L"ac_client.exe");
    hprocess = OpenProcess(PROCESS_ALL_ACCESS, NULL, pid);

    while (!GetAsyncKeyState(VK_F6)) {
        if (GetAsyncKeyState(VK_RBUTTON)) {
            DebugCalculateAngle();
            //Sleep(1);
        }
    }
}