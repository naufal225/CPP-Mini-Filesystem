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

// Menandai blok mana saja yang sedang dipakai (true = terpakai).
void peta_blok(bool terpakai[])
{
    for (int b = 0; b < N_BLOCKS; b++)
        terpakai[b] = false;
    terpakai[0] = true; // blok 0 = direktori
    for (int i = 0; i < MAX_FILES; i++)
        if (dir[i].used)
        {
            uint32_t jml = (dir[i].size + BLOCK - 1) / BLOCK;
            for (uint32_t b = dir[i].start; b < dir[i].start + jml && b < N_BLOCKS; b++)
                terpakai[b] = true;
        }
}

// First-fit: cari celah pertama yang punya nblk blok kosong BERURUTAN.
// Mengembalikan nomor blok awal, atau -1 kalau tidak ada celah yang cukup.
int cari_celah(uint32_t nblk)
{
    if (nblk == 0)
        return 1; // berkas kosong tidak butuh blok
    bool terpakai[N_BLOCKS];
    peta_blok(terpakai);
    uint32_t run = 0; // panjang deretan blok kosong saat ini
    for (uint32_t b = 1; b < N_BLOCKS; b++)
    {
        run = terpakai[b] ? 0 : run + 1;
        if (run == nblk)
            return static_cast<int>(b - nblk + 1);
    }
    return -1;
}

// Jumlah seluruh blok kosong (berurutan atau tidak).
uint32_t hitung_bebas()
{
    bool terpakai[N_BLOCKS];
    peta_blok(terpakai);
    uint32_t n = 0;
    for (int b = 1; b < N_BLOCKS; b++)
        if (!terpakai[b])
            n++;
    return n;
}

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
    int start = cari_celah(nblk);
    if (start < 0)
    {
        if (hitung_bebas() >= nblk)
            cout << "gagal: blok bebas cukup tetapi terpecah-pecah (fragmentasi eksternal)\n";
        else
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
    save_dir();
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
    save_dir();
    return 0;
}

void bantuan()
{
    cout << "pakai:\n"
         << "  minifs format YA          (hapus SEMUA berkas)\n"
         << "  minifs put <nama> <isi>   (isi boleh beberapa kata)\n"
         << "  minifs ls\n"
         << "  minifs cat <nama>\n"
         << "  minifs rm <nama>\n";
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
    int hasil = 0;

    if (cmd == "ls" && argc == 2)
        ls();
    else if (argc >= 4 && cmd == "put")
    {
        string text = argv[3];

        for (int i = 4; i < argc; i++)
        {
            text += " ";
            text += argv[i];
        }
        if (put(argv[2], text) == 0)
        {
            cout << "file berhasil ditulis\n";
        }
        else
        {
            hasil = 1;
        }
    }
    else if (argc == 3 && cmd == "cat")
        cat(argv[2]);
    else if (argc >= 3 && cmd == "rm")
    {
        if (rm(argv[2]) == 0)
        {
            cout << "file berhasil dihapus\n";
        }
        else
        {
            hasil = 1;
        }
    }
    else if (cmd == "format" && argc == 3 && string(argv[2]) == "YA")
    {
        format_disk();
        cout << "disk berhasil diformat\n";
    }
    else if (cmd == "format")
    {
        cout << "SEMUA berkas akan hilang. Jalankan: minifs format YA\n";
        hasil = 1;
    }
    else
    {
        bantuan();
        hasil = 1;
    }

    disk.close();
    return hasil;
}