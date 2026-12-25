// SpeedBreaker tests. GPL-3.0-or-later (see COPYING).
//
// NFSMW_MV_GPU_TIME=1 (gpu/renderer.cpp, the boot-to-race branch's motion blur profiling): every
// 120 frames a [mvtime] line gives the GPU time per frame of the pass holding the race combine
// (ps_d52a5eb6, where the game's original motion blur lives), the world passes (the scene depth
// surface) and the whole frame, from timestamp pairs in four rotating halves of the pass
// profiler's pool, read without waiting for the GPU. This branch has no Motion Blur setting,
// per-object blur or JFA: no Off variant, shot combine, JFA or velocity clear categories.
// renderer.cpp is read (argv[1]).
// From the repo root:
//   clang++ -std=c++20 -O2 -Iruntime tests/mv_gpu_time_test.cpp -o build/mv_gpu_time_test &&
//   build/mv_gpu_time_test runtime/gpu/renderer.cpp
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static int s_failures = 0;
#define CHECK(cond, ...)                                                    \
    do                                                                      \
    {                                                                       \
        if (!(cond))                                                        \
        {                                                                   \
            s_failures++;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
        }                                                                   \
    } while (0)

static std::string ReadText(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

// The source without whitespace: the checks are about the code, not its layout.
static std::string Squash(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (char c : s)
        if (c != ' ' && c != '\n' && c != '\r' && c != '\t')
            out += c;
    return out;
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s runtime/gpu/renderer.cpp\n", argv[0]);
        return 2;
    }
    const std::string all = Squash(ReadText(argv[1]));
    auto has = [&](const char* s) { return all.find(s) != std::string::npos; };

    // The switch: off unless NFSMW_MV_GPU_TIME is set and not '0'.
    CHECK(has("constbools_mvTime=[]{constchar*v=std::getenv(\"NFSMW_MV_GPU_TIME\");returnv&&v[0]&&v[0]!='0';}();"),
        "NFSMW_MV_GPU_TIME switches the tool on");
    // Without the tool the pass profiler is as it was: 512 queries, NFSMW_PASS_PROFILE only.
    CHECK(has("uint32_ts_passQueryLimit=512;") && has("if(s_profileFrame>=0||s_mvTime)") &&
              has("qpci.queryCount=s_mvTime?kMvHalves*kMvHalfQueries:512;") && has("if(s_mvTime)s_passQueryLimit=kMvHalfQueries;"),
        "512 queries without the tool, four halves of 1024 with it");
    CHECK(has("if(s_profiling&&s_passQueryNext+2<=s_passQueryLimit)"), "BeginPass's pairs follow the limit");
    // The tool forces the renderer's GPU timestamps on.
    CHECK(has("if(constchar*v=std::getenv(\"NFSMW_GPU_TIMING\");s_mvTime||(v&&v[0]=='1')||(!(v&&v[0]=='0')&&hfr::Enabled()))"),
        "GPU timestamps on with the tool");
    // Categories: the race combine shader and the scene's depth surface. Only these two: the
    // branch has no cutscene shot combine, JFA dilation or velocity clear to time.
    CHECK(has("enum:uint8_t{kMvPassOther=0,kMvPassCombine=1,kMvPassScene=2};"), "three categories: other, combine, scene");
    CHECK(has("if(s_ps->hash==gpu::bloom::kCombinePs)pi.cat=kMvPassCombine;"), "the race combine pass is the blur shader's");
    CHECK(has("constboolscenePass=depth&&depth->pitch==1280&&(depth->base==1024||depth->base==1312||depth->base==1328)&&(!color[0]||(!color[0]->depth&&color[0]->base==0&&color[0]->pitch==depth->pitch));"),
        "the world's passes are the scene depth surface under the main colour surface");
    CHECK(has("-1,-1,uint8_t(scenePass?kMvPassScene:kMvPassOther)});"), "a pass starts as scene or other; a combine draw overrides it");
    // Reading and printing.
    CHECK(has("boolMvTimeHarvest(MvPendingFrame&f)") && has("voidMvTimePrint(uint64_tframe)"), "harvest and print");
    CHECK(has("if(s_mvTime&&s_vk)") && has("if(frame%120==0)MvTimePrint(frame);"), "OnSwap harvests, prints every 120 frames and arms the next half");
    CHECK(has("s_mvArmedHalf=(s_mvArmedHalf+1)%kMvHalves;") && has("s_passQueryNext=s_mvArmedHalf*kMvHalfQueries;") &&
              has("s_passQueryLimit=s_passQueryNext+kMvPassQueries;"),
        "the next picture writes the next half, passes below its limit");
    CHECK(has("s_mvLastGpuExecNs=s_gpuExecNs.load(std::memory_order_relaxed);"), "GPU executing from the renderer's timestamps");
    CHECK(has("t.dropped?std::format(\"({}picturesnotreadintime)\",t.dropped).c_str():\"\""), "dropped pictures counted");
    CHECK(has("[mvtime]frame%llu,%lluframes:motionbluroriginal|blurshader(racecombine)%.1fus/framein%.2fpasses/frame|worldpasses%.1fus/framein%.2fpasses/frame|GPUexecuting%.2fms/frame%s%s\\n"),
        "the [mvtime] line: label, blur shader (race combine), world passes, GPU executing");
    // The measurement never flushes (the CPU is not made to wait for the GPU): it reads what is
    // ready and retries the rest on the next swap. And nothing of the benchmark branch's
    // per-object/JFA work may appear in it.
    {
        const size_t mv = all.find("boolMvTimeHarvest(MvPendingFrame");
        const size_t mvEnd = all.find("voidOnSwap(uint64_tframe)", mv);
        CHECK(mv != std::string::npos && mvEnd != std::string::npos && mvEnd > mv, "MvTimeHarvest..MvTimePrint found");
        if (mv != std::string::npos && mvEnd != std::string::npos && mvEnd > mv)
        {
            const std::string region = all.substr(mv, mvEnd - mv);
            CHECK(region.find("Flush()") == std::string::npos, "no Flush in the harvest/print");
            CHECK(region.find("JFA") == std::string::npos && region.find("jfa") == std::string::npos, "no JFA on this branch");
            CHECK(region.find("kMvPassShot") == std::string::npos && region.find("shotUs") == std::string::npos &&
                      region.find("clearUs") == std::string::npos,
                "no shot combine or velocity clear on this branch");
        }
        const size_t swap = all.find("if(s_mvTime&&s_vk)", mvEnd);
        const size_t prof = all.find("if(!s_vk||s_profileFrame<0)return;", mvEnd);
        CHECK(swap != std::string::npos && prof != std::string::npos && swap < prof, "the tool's OnSwap block comes before the pass profiler's");
    }
    if (has("JFABlurEnabled") || has("kMvJfaBase") || has("s_motionBlurSetting"))
    {
        CHECK(false, "the boot-to-race branch has no JFA, per-object blur or Motion Blur setting");
    }

    if (s_failures)
    {
        fprintf(stderr, "%d check(s) FAILED\n", s_failures);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
