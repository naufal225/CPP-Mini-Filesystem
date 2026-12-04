#include <iostream>
#include <iomanip>
#include <fstream>
#include <string>
#include <cstring>
#include <cstdint>
using namespace std;

const int BLOCK = 512;
const int N_BLOCKS = 64;
const int MAX_FILES = 16;

struct Entry
{
    char name[20];
    uint32_t start;
    uint32_t size;
    uint32_t used;
};

static_assert(sizeof(Entry) == 32, "Entry harus berisi 32 byte");
static_assert(sizeof(Entry) * MAX_FILES == BLOCK, "direktori harus pas 1 blok");

fstream disk;
Entry dir[MAX_FILES];

void load_dir()
{
    disk.clear();
    disk.seekp(0, ios::beg);
    disk.read(reinterpret_cast<char *>(dir), sizeof dir);
    if (!disk)
    {
        disk.clear();
        memset(dir, 0, sizeof dir);
    }
}

void save_dir()
{
    disk.clear();
    disk.seekp(0, ios::beg);
    disk.write(reinterpret_cast<const char *>(dir), sizeof dir);
    disk.flush();
}

void format_disk()
{
    char zero[BLOCK] = {0};
    memset(dir, 0, sizeof dir);
    disk.clear();
    disk.seekp(0, ios::beg);
    for (int i = 0; i < N_BLOCKS; i++)
    {
        disk.write(zero, BLOCK);
    }
    save_dir();
}

uint32_t next_free_block()
{
    uint32_t end = 1;
    for (int i = 0; i < MAX_FILES; i++)
    {
        if (dir[i].used)
        {
            uint32_t e = dir[i].start + (dir[i].size + BLOCK - 1) / BLOCK;
            if (e > end)
            {
                end = e;
            }
        }
    }
    return end;
}

int find(const string &name)
{
    for (int i = 0; i < MAX_FILES; i++)
    {
        if (dir[i].used && name == dir[i].name)
            return i;
    }
    return -1;
}

int put(const string &name, const string &text)
{
    if (name.empty() || name.size() >= sizeof dir[0].name)
    {
        cout << "nama kosong atau terlalu panjang (maks 19 huruf)\n";
        return -1;
    }

    if (find(name) >= 0)
    {
        cout << "nama sudah ada\n";
        return -1;
    }

    uint32_t len = static_cast<uint32_t>(text.size());
    uint32_t nblk = (len + BLOCK - 1) / BLOCK;
    uint32_t start = next_free_block();
    if (start + nblk > N_BLOCKS)
    {
        cout << "disk penuh\n";
        return -1;
    }

    int slot = -1;
    for (int i = 0; i < MAX_FILES; i++)
    {
        if (!dir[i].used)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0)
    {
        cout << "direktori penuh\n";
        return -1;
    }

    disk.clear();
    disk.seekp(static_cast<streamoff>(start) * BLOCK, ios::beg);
    disk.write(text.data(), len);

    memset(&dir[slot], 0, sizeof(Entry));
    strncpy(dir[slot].name, name.c_str(), sizeof(dir[slot].name) - 1);
    dir[slot].start = start;
    dir[slot].size = len;
    dir[slot].used = 1;
    return 0;
}

void ls()
{
    cout << left << setw(20) << "NAMA" << right << ' ' << setw(6) << "BLOK" << ' ' << setw(6) << "BYTE" << "\n";
    for (int i = 0; i < MAX_FILES; i++)
    {
        if (dir[i].used)
        {
            cout << left << setw(20) << dir[i].name << right << ' ' << setw(6) << dir[i].start << ' ' << setw(6) << dir[i].size << "\n";
        }
    }
}

void cat(const string &name)
{
    int i = find(name);
    if (i < 0)
    {
        cout << "Tidak ketemu\n";
        return;
    }
    string buf(dir[i].size, '\n');
    disk.clear();
    disk.seekg(static_cast<streamoff>(dir[i].start) * BLOCK, ios::beg);
    disk.read(&buf[0], dir[i].size);
    cout << buf << "\n";
}

int rm(const string &name)
{
    int i = find(name);
    if (i < 0)
    {
        cout << "tidak ketemu\n";
        return -1;
    }
    memset(&dir[i], 0, sizeof(Entry));
    return 0;
}

int main(int argc, char **argv)
{
    disk.open("disk.img", ios::in | ios::out | ios::binary);
    if (!disk)
    {
        disk.clear();
        disk.open("disk.img", ios::in | ios::out | ios::binary | ios::trunc);
        if (!disk)
        {
            cout << "gagal membuka disk.img\n";
            return 1;
        }
        format_disk();
    }
    load_dir();

    string cmd = (argc >= 2) ? argv[1] : "";

    if (cmd == "ls")
        ls();
    else if (argc >= 4 && cmd == "put")
    {
        if (put(argv[2], argv[3]) == 0)
            save_dir();
    }
    else if (argc >= 3 && cmd == "cat")
        cat(argv[2]);
    else if (argc >= 3 && cmd == "rm")
    {
        if (rm(argv[2]) == 0)
            save_dir();
    }
    else
        cout << "pakai: minifs ls | put <nama> <isi> | cat <nama> | rm <nama>\n";

    disk.close();
    return 0;
}