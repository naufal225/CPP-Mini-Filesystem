#include <iostream>
#include <iomanip>
#include <fstream>
#include <string>
#include <cstring>
#include <cstdint>
#include <limits>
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
const char *DISK_FILE = "disk.dat";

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
    if (!disk)
    {
        cout << "gagal menulis data\n";
        return -1;
    }

    memset(&dir[slot], 0, sizeof(Entry));
    strncpy(dir[slot].name, name.c_str(), sizeof(dir[slot].name) - 1);
    dir[slot].start = start;
    dir[slot].size = len;
    dir[slot].used = 1;
    save_dir();
    return 0;
}

void ls() {
    cout << left << setw(20) << "NAMA" << right << ' ' << setw(6) << "BLOK" << ' ' << setw(6) << "BYTE" << "\n";
    for(int i = 0; i < MAX_FILES; i++) {
        if(dir[i].used) {
            cout << left << setw(20) << dir[i].name << right << ' ' << setw(6) << dir[i].start << ' ' << setw(6) << dir[i].size << "\n";
        }
    }
}

void cat(const string& name) {
    int i = find(name);
    if(i < 0) {
        cout << "Tidak ketemu\n";
        return;
    }
    string buf(dir[i].size, '\0');
    disk.clear();
    disk.seekg(static_cast<streamoff>(dir[i].start) * BLOCK, ios::beg);
    disk.read(&buf[0], dir[i].size);
    buf.resize(static_cast<size_t>(disk.gcount()));
    if (disk.gcount() != static_cast<streamsize>(dir[i].size))
    {
        cout << "gagal membaca data\n";
        return;
    }
    cout << buf << "\n";
}

int rm(const string& name) {
    int i = find(name);
    if(i < 0) {
        cout << "tidak ketemu\n";
        return -1;
    }
    memset(&dir[i], 0, sizeof(Entry));
    save_dir();
    return 0;
}

int main()
{
    disk.open(DISK_FILE, ios::in | ios::out | ios::binary);
    if (!disk.is_open())
    {
        disk.open(DISK_FILE, ios::in | ios::out | ios::binary | ios::trunc);
        if (!disk.is_open())
        {
            cout << "gagal membuka atau membuat " << DISK_FILE << "\n";
            return 1;
        }
        format_disk();
    }
    else
    {
        load_dir();
    }

    for (;;)
    {
        cout << "\nMini Filesystem\n"
             << "1. format\n"
             << "2. tulis file (put)\n"
             << "3. daftar file (ls)\n"
             << "4. baca file (cat)\n"
             << "5. hapus file (rm)\n"
             << "0. keluar\n"
             << "pilihan: ";

        int choice;
        if (!(cin >> choice))
        {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "pilihan tidak valid\n";
            continue;
        }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        if (choice == 0)
        {
            break;
        }

        string name;
        switch (choice)
        {
        case 1:
            format_disk();
            cout << "disk berhasil diformat\n";
            break;
        case 2:
            cout << "nama (maks 19 huruf): ";
            getline(cin, name);
            cout << "isi teks: ";
            {
                string text;
                getline(cin, text);
                if (put(name, text) == 0)
                {
                    cout << "file berhasil ditulis\n";
                }
            }
            break;
        case 3:
            ls();
            break;
        case 4:
            cout << "nama: ";
            getline(cin, name);
            cat(name);
            break;
        case 5:
            cout << "nama: ";
            getline(cin, name);
            if (rm(name) == 0)
            {
                cout << "file berhasil dihapus\n";
            }
            break;
        default:
            cout << "pilihan tidak valid\n";
            break;
        }
    }

    disk.close();
    return 0;
}