// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING).
#include <gpu/motion_vectors.h>
#include <cassert>
#include <unordered_map>

static uint64_t PrepareVehicle(int owns)
{
    using namespace motionvectors;
    static uint64_t frame = 1000;
    frame += 16;
    g_entries = {};
    g_localCars.clear();
    g_strictOwnership = false;
    g_drawBufferCount = 1;
    g_drawBuffers[0] = owns == 1 ? 0x1008 : 0x2000;
    Vehicle car;
    car.id = 7;
    if (owns >= 0)
        car.buffers = std::make_shared<const std::vector<uint32_t>>(std::vector<uint32_t>{ 0x1000, 0x1100 });
    Entry& previous = g_entries[(frame - 1) % g_entries.size()];
    previous.picture = frame - 1;
    previous.cut = false;
    previous.vehicles = { car };
    car.world[12] = 0.25f;
    Entry& current = g_entries[frame % g_entries.size()];
    current.picture = frame;
    current.cut = false;
    current.vehicles = { car };
    return frame;
}

static void TestVehicleBufferOwnership()
{
    using namespace motionvectors;
    for (const int owns : { 0, -1 })
    {
        const uint64_t frame = PrepareVehicle(owns);
        const Matrix clip = g_entries[frame % g_entries.size()].vehicles[0].world;
        Matrix reprojection;
        assert(!VehicleLocalMotion(frame, 42, clip, reprojection, LookupPictures(frame)));
    }
    for (const float partOffset : { 0.0f, 5.0f })
    {
        const uint64_t frame = PrepareVehicle(1);
        Matrix clip = g_entries[frame % g_entries.size()].vehicles[0].world;
        clip[12] += partOffset;
        Matrix reprojection;
        const PictureCache& pictures = LookupPictures(frame);
        assert(VehicleLocalMotion(frame, 42, clip, reprojection, pictures));
        assert(std::fabs(reprojection[12] + 0.25f) < 1e-5f);
        g_drawBuffers[0] = 0x2000;
        assert(!VehicleLocalMotion(frame, 42, clip, reprojection, pictures));
    }

#ifdef _WIN32
    _putenv_s("NFSMW_MV_GENERIC", "1");
#else
    setenv("NFSMW_MV_GENERIC", "1", 1);
#endif
    for (const int owns : { 0, -1 })
    {
        const uint64_t frame = PrepareVehicle(owns);
        const Matrix clip = g_entries[frame % g_entries.size()].vehicles[0].world;
        Matrix reprojection;
        assert(NoteDraw(frame, 42, clip, reprojection, LookupPictures(frame)) == DrawMotion::Static);
    }
}

static motionvectors::SmackableScope Smackable(uint64_t picture, uint64_t generation, uint32_t node, float x)
{
    motionvectors::SmackableScope scope;
    scope.picture = picture;
    scope.generation = generation;
    scope.node = node;
    scope.mesh = 0xA9CA1F80;
    scope.view = 0x82800000;
    scope.indices = 0x1000;
    scope.count = 6;
    scope.world[12] = x;
    return scope;
}

static void TestSmackableCommandSpace()
{
    using namespace motionvectors;
    constexpr uint32_t device = 0x100, trigger = 0x2000, limit = trigger + 160;
    const auto packet = EncodeSmackableScope(Smackable(10, 1, 0, 0.0f));
    for (const uint32_t cursor : { trigger - 120, trigger - 4, trigger, trigger + 4 })
    {
        std::unordered_map<uint32_t, uint32_t> memory = {
            { device, cursor }, { device + 4, limit }, { device + 8, trigger }, { cursor, 0xDEADBEEF }
        };
        uint32_t flushes = 0;
        const auto flush = [&] {
            ++flushes;
            const uint32_t alignedNext = (cursor + 35) & ~31u;
            const bool rollover = alignedNext > trigger;
            memory[device] = rollover ? 0x3000 : alignedNext - 4;
            memory[device + 4] = rollover ? 0x4000 : limit;
            memory[device + 8] = memory[device + 4] - 160;
        };
        WriteSmackablePacket(device, packet,
            [&](uint32_t address) { return memory.at(address); },
            [&](uint32_t address, uint32_t word) { memory[address] = word; }, flush);
        assert(flushes == (cursor > trigger ? 1u : 0u));
        const uint32_t start = cursor > trigger ? 0x3000 : cursor;
        assert(memory.at(cursor) == 0xDEADBEEF);
        assert(memory.at(device) == start + sizeof(packet));
        assert(memory.at(device) < memory.at(device + 4));
        for (size_t i = 0; i < packet.size(); ++i)
            assert(memory.at(start + uint32_t(i + 1) * 4) == packet[i]);
    }

    for (const uint32_t cursor : { 0u, trigger - 1, 0xFFFFFFFCu })
    {
        uint32_t stores = 0;
        const auto load = [&](uint32_t address) {
            return address == device ? cursor : 0xFFFFFFFFu;
        };
        bool rejected = false;
        try
        {
            WriteSmackablePacket(device, packet, load,
                [&](uint32_t, uint32_t) { ++stores; }, [] {});
        }
        catch (const std::runtime_error&)
        {
            rejected = true;
        }
        assert(rejected && !stores);
    }

    uint32_t stores = 0;
    bool rejected = false;
    try
    {
        WriteSmackablePacket(device, packet,
            [&](uint32_t address) { return address == device ? trigger : trigger + uint32_t(sizeof(packet)); },
            [&](uint32_t, uint32_t) { ++stores; }, [] {});
    }
    catch (const std::runtime_error&)
    {
        rejected = true;
    }
    assert(rejected && !stores);
}

static void TestSmackablePackets()
{
    using namespace motionvectors;
    const auto source = Smackable(0x100000005ull, 0x200000007ull, 9, -12.5f);
    auto packet = EncodeSmackableScope(source);
    SmackableScope decoded;
    assert(DecodeSmackableScope(std::span(packet).subspan(1), decoded));
    assert(EncodeSmackableScope(decoded) == packet);
    SetSmackableScope(decoded);
    assert(SmackableScopeMatches(source.picture, 0x1002, 5));
    assert(!SmackableScopeMatches(source.picture + 1, 0x1000, 6));
    assert(!SmackableScopeMatches(source.picture, 0x1001, 1));
    assert(!SmackableScopeMatches(source.picture, 0x1000, 0));
    assert(!SmackableScopeMatches(source.picture, 0x1002, 6));
    assert(!SmackableScopeMatches(source.picture, 0x1000, 0xFFFFFFFF));
    packet[2] = 2;
    assert(!DecodeSmackableScope(std::span(packet).subspan(1), decoded));
    assert(!decoded.generation);
    assert(!DecodeSmackableScope(std::span(packet).subspan(2), decoded));
    packet = EncodeSmackableScope({});
    assert(DecodeSmackableScope(std::span(packet).subspan(1), decoded));
    SetSmackableScope(decoded);
    assert(!SmackableScopeMatches(source.picture, 0x1000, 6));
    SetSmackableScope(source);
    NoteSmackableSwap(1);
    assert(!SmackableScopeMatches(source.picture, 0x1000, 6));
}

static motionvectors::DrawMotion DrawSmackable(const motionvectors::SmackableScope& scope,
    motionvectors::Matrix& reprojection, float cameraX = 0.0f, bool cut = false)
{
    using namespace motionvectors;
    Entry& camera = g_entries[scope.picture % g_entries.size()];
    camera = {};
    camera.picture = scope.picture;
    camera.serial = scope.picture;
    camera.cut = cut;
    camera.viewProjection[12] = cameraX;
    SetSmackableScope(scope);
    return NoteSmackableDraw(scope.picture, 0x580d1cb7, scope.indices, scope.count,
        Multiply(scope.world, camera.viewProjection), reprojection);
}

static void TestSmackableHistory()
{
    using namespace motionvectors;
    g_smackableHistory.clear();
    Matrix reprojection;
    assert(DrawSmackable(Smackable(200, 1, 0, 0.0f), reprojection) == DrawMotion::NoPrevious);
    assert(DrawSmackable(Smackable(200, 2, 0, 1.0f), reprojection) == DrawMotion::NoPrevious);
    assert(DrawSmackable(Smackable(201, 2, 0, 0.0f), reprojection) == DrawMotion::Moving);
    assert(std::fabs(reprojection[12] - 1.0f) < 1e-5f);
    assert(DrawSmackable(Smackable(201, 1, 0, 1.0f), reprojection) == DrawMotion::Moving);
    assert(std::fabs(reprojection[12] + 1.0f) < 1e-5f);
    assert(DrawSmackable(Smackable(201, 1, 0, 1.0f), reprojection) == DrawMotion::Moving);
    assert(std::fabs(reprojection[12] + 1.0f) < 1e-5f);
    assert(DrawSmackable(Smackable(202, 3, 0, 2.0f), reprojection) == DrawMotion::NoPrevious);
    assert(DrawSmackable(Smackable(203, 1, 0, 2.0f), reprojection) == DrawMotion::NoPrevious);

    assert(DrawSmackable(Smackable(204, 1, 0, 2.0f), reprojection, 1.0f) == DrawMotion::Static);
    assert(DrawSmackable(Smackable(205, 1, 0, 3.0f), reprojection, 1.0f, true) == DrawMotion::NoPrevious);

    assert(DrawSmackable(Smackable(210, 4, 0, 0.0f), reprojection) == DrawMotion::NoPrevious);
    assert(DrawSmackable(Smackable(210, 4, 1, 1.0f), reprojection) == DrawMotion::NoPrevious);
    assert(DrawSmackable(Smackable(211, 4, 1, 0.0f), reprojection) == DrawMotion::Moving);
    assert(std::fabs(reprojection[12] - 1.0f) < 1e-5f);
    assert(DrawSmackable(Smackable(211, 4, 0, 1.0f), reprojection) == DrawMotion::Moving);
    assert(std::fabs(reprojection[12] + 1.0f) < 1e-5f);
    assert(DrawSmackable(Smackable(211, 4, 0, 2.0f), reprojection) == DrawMotion::NoPrevious);
    assert(DrawSmackable(Smackable(212, 4, 0, 3.0f), reprojection) == DrawMotion::NoPrevious);

    auto unsupported = Smackable(213, 4, 0, 4.0f);
    unsupported.blendMatrices = 0xB0000000;
    assert(DrawSmackable(unsupported, reprojection) == DrawMotion::NoPrevious);
    unsupported.blendMatrices = 0;
    unsupported.world = {};
    assert(DrawSmackable(unsupported, reprojection) == DrawMotion::NoPrevious);

    assert(DrawSmackable(Smackable(300, 5, 0, 0.0f), reprojection) == DrawMotion::NoPrevious);
    auto rotating = Smackable(301, 5, 0, 0.0f);
    rotating.world[0] = rotating.world[5] = 0.0f;
    rotating.world[1] = 1.0f;
    rotating.world[4] = -1.0f;
    assert(DrawSmackable(rotating, reprojection) == DrawMotion::Moving);
    assert(std::fabs(reprojection[1] + 1.0f) < 1e-5f && std::fabs(reprojection[4] - 1.0f) < 1e-5f);
}

int main()
{
    using namespace motionvectors;
    TestVehicleBufferOwnership();
    TestSmackableCommandSpace();
    TestSmackablePackets();
    TestSmackableHistory();
    assert(IndexPhysicalAddress(0x897CAC00) == 0x097CAC00);
    assert(IndexPhysicalAddress(0xA97CAC00) == 0x097CAC00);
    assert(IndexPhysicalAddress(0xE97CAC00) == 0x097CBC00);
    g_guestPictures.store(64);
    ExcludeGeometry({ { 0x1000, 324 } });
    ExcludeGeometry({ { 0x2000, 6 } });
    assert(DrawExcluded(64, 0x1000, 324));
    assert(DrawExcluded(64, 0x1002, 323));
    assert(DrawExcluded(64, 0x1286, 1));
    assert(DrawExcluded(64, 0x2000, 6));
    assert(!DrawExcluded(64, 0x0FFE, 324));
    assert(!DrawExcluded(64, 0x1001, 1));
    assert(!DrawExcluded(64, 0x1002, 324));
    assert(!DrawExcluded(64, 0x1288, 1));
    assert(!DrawExcluded(64, 0x1000, 0));
    assert(!DrawExcluded(64, 0x1000, 0xFFFFFFFF));
    assert(!DrawExcluded(65, 0x1000, 324));

    g_guestPictures.store(80);
    ExcludeGeometry({ { 0x3000, 12 } });
    assert(!DrawExcluded(64, 0x1000, 324));
    assert(!DrawExcluded(80, 0x1000, 324));
    assert(DrawExcluded(80, 0x3000, 12));
}
