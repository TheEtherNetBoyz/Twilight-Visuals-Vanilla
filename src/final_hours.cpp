#include "final_hours.hpp"

#include "runtime.hpp"
#include "environment.hpp"
#include "interpolation.hpp"

#include "d/d_com_inf_game.h"
#include "d/d_bg_s_gnd_chk.h"
#include "d/d_kankyo.h"
#include "d/d_particle_name.h"
#include "d/d_vibration.h"
#include "d/actor/d_a_player.h"
#include "Z2AudioLib/Z2AudioMgr.h"
#include "Z2AudioLib/Z2SeMgr.h"
#include "JSystem/J3DGraphBase/J3DDrawBuffer.h"
#include "m_Do/m_Do_ext.h"
#include "SSystem/SComponent/c_math.h"

#include <algorithm>

namespace twilight_visuals::final_hours {
namespace {

constexpr int kRockCount = 28;
constexpr int kQuakeMinDuration = 120;  // 2 seconds at the game's 60 Hz simulation rate.
constexpr int kQuakeMaxDuration = 420;  // 7 seconds.
constexpr int kQuakeMinGap = 720;       // 12 seconds between events.
constexpr int kQuakeMaxGap = 1080;      // 18 seconds between events.
constexpr int kFirstQuake = 360;

struct Rock {
    cXyz position{};
    cXyz velocity{};
    f32 scale{};
    f32 rotation{};
    f32 spin{};
    int age{};
    bool active{};
};

class FallingRockPacket final : public J3DPacket {
public:
    Rock rocks[kRockCount]{};
    J3DModel* models[kRockCount]{};
    J3DModelData* modelData{};

    bool ensure_models() {
        J3DModelData* loadedModelData = static_cast<J3DModelData*>(
            dComIfG_getObjectRes("M_Volcbal", 3));
        if (loadedModelData == nullptr) {
            const cPhs_Step phase = dComIfG_resLoad(&phaseRequest, "M_Volcbal");
            if (phase != cPhs_COMPLEATE_e) return false;
            loadedModelData = static_cast<J3DModelData*>(
                dComIfG_getObjectRes("M_Volcbal", 3));
        }

        if (loadedModelData == nullptr) return false;
        if (modelData == loadedModelData) return true;

        destroy_models();
        modelData = loadedModelData;
        for (int i = 0; i < kRockCount; ++i) {
            models[i] = mDoExt_J3DModel__create(modelData, 0x80000, 0x11000084);
            if (models[i] == nullptr) {
                destroy_models();
                return false;
            }
        }
        return true;
    }

    void destroy_models() {
        for (J3DModel*& model : models) {
            if (model != nullptr) {
                JKR_DELETE(model);
                model = nullptr;
            }
        }
        modelData = nullptr;
    }

    void prepare_models() {
        if (modelData == nullptr) return;
        dKy_tevstr_c tevStr;
        for (int i = 0; i < kRockCount; ++i) {
            const Rock& rock = rocks[i];
            if (!rock.active || models[i] == nullptr) continue;

            mDoMtx_stack_c::transS(rock.position.x, rock.position.y, rock.position.z);
            const s16 rotation = static_cast<s16>(rock.rotation * (32768.0f / 3.1415927f));
            mDoMtx_stack_c::YrotM(rotation);
            mDoMtx_stack_c::XrotM(static_cast<s16>(rotation * 0.73f));
            models[i]->setBaseScale(cXyz(rock.scale, rock.scale, rock.scale));
            models[i]->setBaseTRMtx(mDoMtx_stack_c::get());

            cXyz lightPosition = rock.position;
            g_env_light.settingTevStruct(0, &lightPosition, &tevStr);
            g_env_light.setLightTevColorType_MAJI(models[i], &tevStr);
            mDoExt_modelUpdateDL(models[i]);
        }
    }

    void draw() override {}

private:
    request_of_phase_process_class phaseRequest{};
};

FallingRockPacket s_packet;
u32 s_randomState = 0x6A09E667;
int s_frame{};
int s_spawnTimer{};
int s_quakeTimer{};
int s_quakeRemaining{};
bool s_quakeActive{};

u32 random_value() {
    s_randomState ^= s_randomState << 13;
    s_randomState ^= s_randomState >> 17;
    s_randomState ^= s_randomState << 5;
    return s_randomState;
}

f32 random_range(f32 minimum, f32 maximum) {
    const f32 unit = static_cast<f32>(random_value() & 0x00FFFFFF) /
                     static_cast<f32>(0x01000000);
    return minimum + (maximum - minimum) * unit;
}

bool active() {
    return visual_effects_active() && !palace_excluded() &&
           runtime_settings().style == Style::FinalHours;
}

void spawn(Rock& rock, const cXyz& center) {
    rock.position.set(center.x + random_range(-1700.0f, 1700.0f),
                      center.y + random_range(850.0f, 2100.0f),
                      center.z + random_range(-1700.0f, 1700.0f));
    rock.velocity.set(random_range(-1.4f, 1.4f), random_range(-22.0f, -12.0f),
                      random_range(-1.4f, 1.4f));
    // The native M_Volcbal model is authored at the game's normal volcanic-ball
    // scale. Keep the variation close to the original actor rather than using
    // the old polygon shard dimensions.
    rock.scale = random_range(0.72f, 1.18f);
    rock.rotation = random_range(0.0f, 6.2831853f);
    rock.spin = random_range(-0.18f, 0.18f);
    rock.age = 0;
    rock.active = true;
}

void spawn_impact_effects(cXyz position) {
    dBgS_GndChk check;
    cXyz probe = position;
    probe.y += 260.0f;
    check.SetPos(&probe);
    const f32 ground = dComIfG_Bgsp().GroundCross(&check);
    if (ground != -G_CM3D_F_INF) position.y = ground + 3.0f;

    // These are the game's existing Death Mountain rock-break/fallen-rock
    // particles. Reusing the particle resources gives the drop-in rocks a
    // proper dusty impact without bundling any game assets in the mod.
    dComIfGp_particle_set(0x859B, &position, nullptr, nullptr);
    dComIfGp_particle_set(0x859C, &position, nullptr, nullptr);
    dComIfGp_particle_set(0x859D, &position, nullptr, nullptr);
    dComIfGp_particle_set(0x85A0, &position, nullptr, nullptr);
}

void start_quake_sound() {
    if (Z2AudioMgr* audio = Z2GetAudioMgr(); audio != nullptr) {
        audio->seStartLevel(Z2SE_ENV_VOLCANO_SHAKE, nullptr, 0, 0,
                            1.0f, 1.0f, -1.0f, -1.0f, 0);
    }
}

void stop_quake_sound() {
    if (Z2AudioMgr* audio = Z2GetAudioMgr(); audio != nullptr)
        audio->seStop(Z2SE_ENV_VOLCANO_SHAKE, 0);
}

}  // namespace

void clear() {
    for (Rock& rock : s_packet.rocks) rock.active = false;
    s_frame = 0;
    s_spawnTimer = 0;
    if (s_quakeActive) {
        dComIfGp_getVibration().StopQuake(0x7E);
        stop_quake_sound();
    }
    s_quakeTimer = 0;
    s_quakeRemaining = 0;
    s_quakeActive = false;
}

void update() {
    if (!active() || !dusk::frame_interp::is_sim_frame()) {
        if (!active()) clear();
        return;
    }

    auto* player = dComIfGp_getLinkPlayer();
    if (player == nullptr) return;
    s_packet.ensure_models();
    const cXyz center = player->current.pos;
    ++s_frame;

    if (s_quakeActive) {
        if (--s_quakeRemaining <= 0) {
            dComIfGp_getVibration().StopQuake(0x7E);
            stop_quake_sound();
            s_quakeActive = false;
            s_quakeTimer = static_cast<int>(random_range(
                static_cast<f32>(kQuakeMinGap), static_cast<f32>(kQuakeMaxGap)));
        }
        if (s_quakeActive) start_quake_sound();
    } else if (s_quakeTimer > 0) {
        --s_quakeTimer;
    } else if (s_frame >= kFirstQuake) {
        dComIfGp_getVibration().StartQuake(VIBMODE_Q_POWER2, 0x7E,
                                           cXyz(0.0f, 1.0f, 0.0f));
        start_quake_sound();
        s_quakeActive = true;
        s_quakeRemaining = static_cast<int>(random_range(
            static_cast<f32>(kQuakeMinDuration), static_cast<f32>(kQuakeMaxDuration + 1)));
    }

    if (s_spawnTimer > 0) --s_spawnTimer;
    if (s_spawnTimer == 0) {
        for (Rock& rock : s_packet.rocks) {
            if (!rock.active) {
                spawn(rock, center);
                break;
            }
        }
        s_spawnTimer = 8;
    }

    for (Rock& rock : s_packet.rocks) {
        if (!rock.active) continue;
        rock.position += rock.velocity;
        rock.velocity.y -= 0.22f;
        rock.velocity.x *= 0.999f;
        rock.velocity.z *= 0.999f;
        rock.rotation += rock.spin;
        ++rock.age;
        dBgS_GndChk groundCheck;
        cXyz groundProbe = rock.position;
        groundProbe.y += 220.0f;
        groundCheck.SetPos(&groundProbe);
        const f32 ground = dComIfG_Bgsp().GroundCross(&groundCheck);
        if (ground != -G_CM3D_F_INF && rock.position.y <= ground + 4.0f) {
            spawn_impact_effects(rock.position);
            rock.active = false;
            continue;
        }
        if (rock.age > 150 || rock.position.y < center.y - 180.0f ||
            (rock.position - center).abs2() > 16000000.0f)
            rock.active = false;
    }
}

void draw() {
    if (!active()) return;
    bool hasActiveRock = false;
    for (const Rock& rock : s_packet.rocks) {
        if (rock.active) {
            hasActiveRock = true;
            break;
        }
    }
    if (!hasActiveRock || s_packet.modelData == nullptr) return;

    // Model packets must be prepared while the host draw lists are being
    // assembled. Calling mDoExt_modelUpdateDL from a later J3DPacket::draw()
    // callback submits the model after those lists have already been consumed.
    dComIfGd_setList();
    s_packet.prepare_models();
}

}  // namespace twilight_visuals::final_hours
