//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2026 SuperTuxKart-Team
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

/** spm-dump: parses a .spm mesh exactly the way SPMeshLoader::decompress()
 *  does and prints a summary plus a checksum of every value read.
 *  Built for both PC and PS3 from this one file: identical output on both
 *  means the big-endian read path is correct. */

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// PS3 system headers must come before the STK ones: PSL1GHT defines global
// u64/s64 types, and ge_animation.hpp's `using namespace irr` brings in
// irr::u64/irr::s64, which makes later uses of those names ambiguous.
#ifdef __PPU__
#include <net/net.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/process.h>
#include <sys/systime.h>
#include <lv2/process.h>
#endif

#include "ge_endian.hpp"
#include "ge_animation.hpp"

#ifdef __PPU__
#ifndef DUMP_PC_IP
#define DUMP_PC_IP "192.168.15.105"
#endif
#define DUMP_PORT 18194
#define DUMP_FILE "/dev_hdd0/tmp/spm-dump/konqi.spm"
// Copy of everything sent over UDP, fetch it over FTP if nothing arrives
#define DUMP_LOG "/dev_hdd0/tmp/spm-dump/result.txt"
// PS3LoadX, so each run returns there ready for the next "make run"
#define RELOAD_SELF "/dev_hdd0/game/PSL145310/RELOAD.SELF"
static int g_socket = -1;
static FILE* g_log = NULL;
#endif

// ----------------------------------------------------------------------------
/** printf on PC, UDP to the PC (read with `nc -lu 18194`) on PS3. */
static void out(const char* fmt, ...)
{
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
#ifdef __PPU__
    if (g_socket >= 0)
        netSend(g_socket, buf, strlen(buf), 0);
    if (g_log)
    {
        fputs(buf, g_log);
        fflush(g_log);
    }
#else
    fputs(buf, stdout);
#endif
}   // out

// ----------------------------------------------------------------------------
/** Minimal irrlicht IReadFile over a C FILE*, so the real STK read helpers
 *  (Endian::readLE, GE::Armature::read) can be used unchanged. */
class StdReadFile : public irr::io::IReadFile
{
    FILE* m_file;
    irr::io::path m_name;
public:
    explicit StdReadFile(const char* name)
        : m_file(fopen(name, "rb")), m_name(name) {}
    ~StdReadFile() { if (m_file) fclose(m_file); }
    bool ok() const { return m_file != NULL; }
    virtual irr::s32 read(void* buffer, irr::u32 size)
        { return (irr::s32)fread(buffer, 1, size, m_file); }
    virtual bool seek(long pos, bool relative = false)
        { return fseek(m_file, pos, relative ? SEEK_CUR : SEEK_SET) == 0; }
    virtual long getSize() const
    {
        long cur = ftell(m_file);
        fseek(m_file, 0, SEEK_END);
        long size = ftell(m_file);
        fseek(m_file, cur, SEEK_SET);
        return size;
    }
    virtual long getPos() const { return ftell(m_file); }
    virtual const irr::io::path& getFileName() const { return m_name; }
};   // StdReadFile

// ----------------------------------------------------------------------------
/** Folds one 32-bit value into the running checksum.
 *  The PC and the PS3 must produce the same checksum for the same file. */
static uint32_t hashMix(uint32_t hash, uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
    {
        uint32_t byte = (value >> shift) & 0xFF;
        hash ^= byte;
        hash *= 16777619;
    }
    return hash;
}   // hashMix

static uint32_t hashFloat(uint32_t hash, float f)
{
    uint32_t bits;
    memcpy(&bits, &f, 4);
    return hashMix(hash, bits);
}   // hashFloat

// ----------------------------------------------------------------------------
static int dump(const char* path)
{
    StdReadFile f(path);
    if (!f.ok())
    {
        out("cannot open %s\n", path);
        return 1;
    }
    char header[2];
    f.read(header, 2);
    if (header[0] != 'S' || header[1] != 'P')
    {
        out("not a spm file\n");
        return 1;
    }
    uint8_t byte = 0;
    f.read(&byte, 1);
    const int version = byte >> 3;
    const int type = byte & ~0x08;
    f.read(&byte, 1);
    const bool read_normal = byte & 0x01;
    const bool read_vcolor = byte >> 1 & 0x01;
    const bool read_tangent = byte >> 2 & 0x01;
    const bool skinned = type == 1;
    out("file     %s\n", path);
    out("version  %d  type %s  normal %d  vcolor %d  tangent %d\n", version,
        type == 0 ? "SPMS" : skinned ? "SPMA" : "SPMN", read_normal,
        read_vcolor, read_tangent);
    if (type == 0)
    {
        out("space partitioned mesh not supported\n");
        return 1;
    }

    float bbox[6];
    Endian::readLE(&f, bbox, 6);
    out("bbox     (%.4f %.4f %.4f) - (%.4f %.4f %.4f)\n", bbox[0], bbox[1],
        bbox[2], bbox[3], bbox[4], bbox[5]);

    // Materials: only whether each has texture 1 / 2 matters for parsing
    uint16_t mat_count = 0;
    Endian::readLE(&f, &mat_count);
    std::vector<std::pair<bool, bool> > uv_flags;
    for (unsigned i = 0; i < mat_count; i++)
    {
        uint8_t len = 0;
        std::string tex[2];
        for (unsigned t = 0; t < 2; t++)
        {
            f.read(&len, 1);
            tex[t].resize(len);
            if (len > 0)
                f.read(&tex[t][0], len);
        }
        uv_flags.emplace_back(!tex[0].empty(), !tex[1].empty());
        out("material %u  \"%s\" \"%s\"\n", i, tex[0].c_str(), tex[1].c_str());
    }

    // Meshes: same field order as SPMeshLoader::decompress()
    uint32_t hash = 2166136261u;
    unsigned total_vertices = 0, total_indices = 0, buffers = 0;
    uint16_t section_count = 0;
    Endian::readLE(&f, &section_count);
    for (unsigned s = 0; s < section_count; s++)
    {
        uint16_t mesh_count = 0;
        Endian::readLE(&f, &mesh_count);
        for (unsigned m = 0; m < mesh_count; m++, buffers++)
        {
            uint32_t vertices_count = 0, indices_count = 0;
            uint16_t mat_id = 0;
            Endian::readLE(&f, &vertices_count);
            Endian::readLE(&f, &indices_count);
            Endian::readLE(&f, &mat_id);
            if (mat_id >= uv_flags.size())
            {
                out("bad material id %u in buffer %u\n", mat_id, buffers);
                return 1;
            }
            const bool uv_one = uv_flags[mat_id].first;
            const bool uv_two = uv_flags[mat_id].second;
            for (unsigned v = 0; v < vertices_count; v++)
            {
                float pos[3];
                Endian::readLE(&f, pos, 3);
                for (unsigned k = 0; k < 3; k++)
                    hash = hashFloat(hash, pos[k]);
                if (read_normal)
                {
                    uint32_t packed;
                    Endian::readLE(&f, &packed);
                    hash = hashMix(hash, packed);
                }
                if (read_vcolor)
                {
                    uint8_t ci = 0;
                    f.read(&ci, 1);
                    if (ci != 128)
                    {
                        uint8_t rgb[3];
                        f.read(rgb, 3);
                        hash = hashMix(hash,
                            rgb[0] << 16 | rgb[1] << 8 | rgb[2]);
                    }
                }
                if (uv_one)
                {
                    int16_t hf[2];
                    Endian::readLE(&f, hf, 2);
                    hash = hashMix(hash, (uint16_t)hf[0] << 16 | (uint16_t)hf[1]);
                    if (uv_two)
                    {
                        Endian::readLE(&f, hf, 2);
                        hash = hashMix(hash,
                            (uint16_t)hf[0] << 16 | (uint16_t)hf[1]);
                    }
                    if (read_tangent)
                    {
                        uint32_t packed;
                        Endian::readLE(&f, &packed);
                        hash = hashMix(hash, packed);
                    }
                }
                if (skinned)
                {
                    int16_t joints[4], weights[4];
                    Endian::readLE(&f, joints, 4);
                    Endian::readLE(&f, weights, 4);
                    for (unsigned k = 0; k < 4; k++)
                    {
                        hash = hashMix(hash, (uint16_t)joints[k] << 16 |
                            (uint16_t)weights[k]);
                    }
                }
            }
            for (unsigned i = 0; i < indices_count; i++)
            {
                uint16_t idx = 0;
                if (vertices_count > 255)
                {
                    Endian::readLE(&f, &idx);
                }
                else
                {
                    uint8_t small = 0;
                    f.read(&small, 1);
                    idx = small;
                }
                hash = hashMix(hash, idx);
            }
            total_vertices += vertices_count;
            total_indices += indices_count;
        }
    }
    out("buffers  %u  vertices %u  indices %u\n", buffers, total_vertices,
        total_indices);

    // Armatures: reuses the real GE::Armature::read from ge_animation.hpp
    if (skinned)
    {
        uint8_t armature_count = 0;
        f.read(&armature_count, 1);
        uint16_t bind_frame = 0;
        Endian::readLE(&f, &bind_frame);
        out("armature count %u  bind frame %u\n", armature_count, bind_frame);
        for (unsigned a = 0; a < armature_count; a++)
        {
            GE::Armature arm;
            arm.read(&f);
            const irr::core::vector3df& loc =
                arm.m_frame_pose_matrices.back().second[0].m_loc;
            out("armature %u  joints %u used %u  frames %u  last frame %d\n",
                a, (unsigned)arm.m_joint_names.size(), arm.m_joint_used,
                (unsigned)arm.m_frame_pose_matrices.size(),
                arm.m_frame_pose_matrices.back().first);
            out("         first joint \"%s\"  last pose loc (%.4f %.4f %.4f)\n",
                arm.m_joint_names[0].c_str(), loc.X, loc.Y, loc.Z);
            hash = hashFloat(hash, loc.X);
        }
    }
    out("bytes    %ld of %ld read\n", f.getPos(), f.getSize());
    out("checksum %08x\n", hash);
    return 0;
}   // dump

// ----------------------------------------------------------------------------
int main(int argc, char* argv[])
{
#ifdef __PPU__
    g_log = fopen(DUMP_LOG, "w");
    netInitialize();
    g_socket = netSocket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(DUMP_PORT);
    inet_pton(AF_INET, DUMP_PC_IP, &addr.sin_addr);
    netConnect(g_socket, (struct sockaddr*)&addr, sizeof(addr));
    // Give the network a moment (ARP lookup of the PC) before sending,
    // packets sent during the lookup can be dropped
    sysUsleep(1000000);
    out("--- spm-dump on PS3 (%s endian) ---\n",
        Endian::isBigEndianHost() ? "big" : "little");
    const int ret = dump(DUMP_FILE);
    out("--- done (%d) ---\n", ret);
    // Let the last packets leave before the socket closes
    sysUsleep(500000);
    netClose(g_socket);
    netDeinitialize();
    if (g_log)
        fclose(g_log);
    FILE* reload = fopen(RELOAD_SELF, "rb");
    if (reload)
    {
        fclose(reload);
        sysProcessExitSpawn2(RELOAD_SELF, NULL, NULL, NULL, 0, 1001,
            SYS_PROCESS_SPAWN_STACK_SIZE_1M);
    }
    return ret;
#else
    if (argc < 2)
    {
        printf("usage: %s file.spm\n", argv[0]);
        return 1;
    }
    out("--- spm-dump on PC (%s endian) ---\n",
        Endian::isBigEndianHost() ? "big" : "little");
    return dump(argv[1]);
#endif
}   // main
