// src/starter_3d_v3.cpp — Minimal C++23 Deterministic 3D Starter (Reify v0.3.0 ABI v3)
//
// Zero external assets · Zero libm calls · Pure alignas(64) POD State.
// Move the amber player beacon (entity:10) across the lit 3D courtyard to align
// with the emerald resonance pad (entity:30) and trigger a deterministic audio cue.
//
// Dual-licensed under Apache-2.0 OR MIT.

#include "ae/abi_v3.h"
#include "ae/core/hash.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t kStateSchemaVersion = 1u;
constexpr uint32_t kMaxEntities        = 32u;
constexpr uint32_t kMaxEventsPerTick   = 32u;
constexpr uint64_t kHashSeed           = 0x5245494659334431ULL; // "REIFY3D1"

// Fixed-point micrometre (um) arena bounds & geometry constants (0 libm)
constexpr int64_t  kArenaHalfUm        = 6000000LL;  // +/- 6.0 m
constexpr int64_t  kStepUm             = 125000LL;   // 0.125 m per input tick
constexpr int64_t  kBeaconStartXUm     = -2000000LL; // -2.0 m
constexpr int64_t  kBeaconStartZUm     = 0LL;
constexpr int64_t  kBeaconYUm          = 800000LL;   // +0.8 m
constexpr int64_t  kTargetXUm          = 2000000LL;  // +2.0 m
constexpr int64_t  kTargetZUm          = 0LL;
constexpr int64_t  kAlignRadiusUm      = 850000LL;   // 0.85 m

constexpr uint32_t kUiPanelBgRgba8     = 0xFF201810u; // #101820 alpha 255
constexpr uint32_t kUiTextFgRgba8      = 0xFFFFFFFFu; // #FFFFFF alpha 255

constexpr uint32_t kEntityFloor        = 1u;
constexpr uint32_t kEntityBeacon       = 10u;
constexpr uint32_t kEntityTargetPad    = 30u;

struct StaticPillar {
    uint32_t id;
    float    pos[3];
    float    scale[3];
};

constexpr StaticPillar kPillars[] = {
    { 20u, { -4.2f, 1.4f, -3.2f }, { 0.8f, 2.8f, 0.8f } },
    { 21u, {  4.2f, 1.4f, -3.2f }, { 0.8f, 2.8f, 0.8f } },
    { 22u, { -4.2f, 1.4f,  3.2f }, { 0.8f, 2.8f, 0.8f } },
    { 23u, {  4.2f, 1.4f,  3.2f }, { 0.8f, 2.8f, 0.8f } },
};

constexpr uint32_t kPillarCount =
    static_cast<uint32_t>(sizeof(kPillars) / sizeof(kPillars[0]));
constexpr uint32_t kTotalEntities = 3u + kPillarCount; // floor + beacon + target + 4 pillars

struct alignas(64) StarterStateV3 {
    uint32_t schema_version;
    uint32_t exec_state;
    uint32_t outcome_id;
    uint32_t active_entities;
    uint64_t seed;
    uint64_t config_xxh3_64;
    uint64_t data_pack_xxh3_64;
    uint64_t tick;
    uint64_t l3_mask;
    uint64_t accepted_commands;
    int64_t  beacon_x_um;
    int64_t  beacon_z_um;
    uint32_t pulse_cooldown;
    uint32_t audio_cue_pending;
    uint32_t last_cause_cmd_id;
    uint32_t _pad0;
    AeRationalClock clock;
    char last_err[64];
};
static_assert(alignof(StarterStateV3) == 64u, "StarterStateV3 must be 64-byte aligned");

int64_t clampI64(int64_t v, int64_t lo, int64_t hi) noexcept {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float umToMeters(int64_t um) noexcept {
    return static_cast<float>(um) * 1.0e-6f;
}

void setMat4(float m[16], float sx, float sy, float sz, float tx, float ty, float tz) noexcept {
    std::memset(m, 0, sizeof(float) * 16u);
    m[0] = sx; m[5] = sy; m[10] = sz; m[15] = 1.0f;
    m[12] = tx; m[13] = ty; m[14] = tz;
}

uint64_t stateHash(const StarterStateV3* s) noexcept {
    const uint64_t words[24] = {
        s->schema_version,
        s->exec_state,
        s->outcome_id,
        s->active_entities,
        s->seed,
        s->config_xxh3_64,
        s->data_pack_xxh3_64,
        s->tick,
        s->l3_mask,
        s->accepted_commands,
        static_cast<uint64_t>(s->beacon_x_um),
        static_cast<uint64_t>(s->beacon_z_um),
        s->pulse_cooldown,
        s->audio_cue_pending,
        s->last_cause_cmd_id,
        s->clock.base_tick,
        s->clock.audio_epoch_sample,
        s->clock.tick_num,
        s->clock.tick_den,
        s->clock.sub_sim_divisor,
        s->clock.audio_sample_hz,
        s->clock.audio_block_frames,
        s->clock.audio_lookahead_frames,
        s->clock.audio_samples_remainder
    };
    return ae::core::xxh3_64(words, sizeof(words), kHashSeed);
}

void v3_get_spec(AeGameSpecV3* out) {
    std::memset(out, 0, sizeof(*out));
    out->abi_version          = AE_ABI_VERSION_3;
    out->struct_size          = sizeof(AeGameSpecV3);
    out->layout_hash          = ae_abi_v3_compute_layout_hash();
    out->default_seed         = 20261230ULL;
    out->state_bytes          = sizeof(StarterStateV3);
    out->state_align          = alignof(StarterStateV3);
    out->state_schema_version = kStateSchemaVersion;
    out->max_entities         = kMaxEntities;
    out->max_hud_slots        = 4u;
    out->max_events_per_tick  = kMaxEventsPerTick;
    out->render_width         = 640u;
    out->render_height        = 360u;
    out->l3_required_cells    = 1u;
    out->hash_algorithm       = AE_HASH_ALGO_XXH3_64;
    out->endianness           = AE_ENDIAN_LITTLE;
    out->capability_flags     = 36ULL;
    out->coords               = ae_coord_contract_default();
    out->clock                = ae_clock_init_60hz_48khz(0ULL);
    std::snprintf(out->game_id, sizeof(out->game_id), "reify_starter_3d");
    std::snprintf(out->version, sizeof(out->version), "0.3.0");
}

int v3_create(uint64_t seed,
              const uint8_t* cfg, uint32_t cfg_len,
              const uint8_t* pack, uint32_t pack_len,
              void* out_state) {
    if (!out_state) return AE_V3_ERR_INVALID_ARG;
    if ((reinterpret_cast<uintptr_t>(out_state) % alignof(StarterStateV3)) != 0u) {
        return AE_V3_ERR_STATE_ALIGN;
    }
    auto* s = static_cast<StarterStateV3*>(out_state);
    std::memset(s, 0, sizeof(*s));
    s->schema_version    = kStateSchemaVersion;
    s->exec_state        = AE_EXEC_RUNNING;
    s->active_entities   = kTotalEntities;
    s->seed              = seed;
    s->config_xxh3_64    = (cfg && cfg_len > 0u) ? ae::core::xxh3_64(cfg, cfg_len, 0ULL) : 0ULL;
    s->data_pack_xxh3_64 = (pack && pack_len > 0u) ? ae::core::xxh3_64(pack, pack_len, 0ULL) : 0ULL;
    s->beacon_x_um       = kBeaconStartXUm;
    s->beacon_z_um       = kBeaconStartZUm;
    s->clock             = ae_clock_init_60hz_48khz(0ULL);
    return AE_V3_OK;
}

void v3_destroy(void*) {}

int v3_step(void* state_buf,
            const AeInputEventV3* events, uint32_t event_count,
            const uint8_t* payload_bytes, uint32_t payload_len,
            const AeHostSpeedV3* host_speed,
            AeStepSummaryV3* out_sum,
            AeCommandResultV3* out_results,
            uint32_t* io_result_count) {
    auto* s = static_cast<StarterStateV3*>(state_buf);
    if (!s || !out_sum) return AE_V3_ERR_INVALID_ARG;
    if (host_speed && host_speed->speed_den == 0u) return AE_V3_ERR_INVALID_ARG;
    if (event_count > kMaxEventsPerTick) {
        if (io_result_count) *io_result_count = event_count;
        return AE_V3_ERR_TRUNCATION;
    }
    if (event_count > 0u && (!events || !out_results || !io_result_count || *io_result_count < event_count)) {
        if (io_result_count) *io_result_count = event_count;
        return AE_V3_ERR_TRUNCATION;
    }
    for (uint32_t i = 0u; i < event_count; ++i) {
        const uint64_t end_off = static_cast<uint64_t>(events[i].payload_offset) +
                                 static_cast<uint64_t>(events[i].payload_len);
        if (events[i].payload_len > 0u && (!payload_bytes || end_off > payload_len)) {
            return AE_V3_ERR_INVALID_ARG;
        }
    }

    const bool paused = (host_speed != nullptr) && (host_speed->speed_num == 0u || host_speed->paused_flag != 0u);
    if (paused) {
        if (event_count > 0u) return AE_V3_ERR_INVALID_ARG;
        if (io_result_count) *io_result_count = 0u;
        std::memset(out_sum, 0, sizeof(*out_sum));
        out_sum->tick = s->tick;
        out_sum->state_hash_64 = stateHash(s);
        out_sum->audio_sample_cursor = ae_clock_event_sample(&s->clock, static_cast<uint32_t>(s->tick), 0u);
        out_sum->exec_state = AE_EXEC_PAUSED;
        out_sum->entity_count = s->active_entities;
        out_sum->speed_den = host_speed->speed_den;
        out_sum->state_schema_version = s->schema_version;
        return AE_V3_OK;
    }

    uint32_t blocks_due = 0u;
    bool sub_sim = false;
    ae_clock_advance_tick(&s->clock, &blocks_due, &sub_sim);

    s->audio_cue_pending = 0u;
    if (s->pulse_cooldown > 0u) {
        --s->pulse_cooldown;
    }

    for (uint32_t i = 0u; i < event_count; ++i) {
        const AeInputEventV3& ev = events[i];
        AeCommandResultV3 r{};
        r.command_id = ev.command_id;
        r.status = AE_CMD_ACCEPTED;

        // Canonical AeActionMap + standalone action IDs for bot/explore
        if (ev.v[0] != 0 || ev.v[1] != 0) {
            const int64_t dx = clampI64(ev.v[0], -1LL, 1LL);
            const int64_t dz = clampI64(ev.v[1], -1LL, 1LL);
            s->beacon_x_um = clampI64(s->beacon_x_um + dx * kStepUm, -kArenaHalfUm, kArenaHalfUm);
            s->beacon_z_um = clampI64(s->beacon_z_um - dz * kStepUm, -kArenaHalfUm, kArenaHalfUm);
        } else if (ev.action == 1u) {
            s->beacon_x_um = clampI64(s->beacon_x_um - kStepUm, -kArenaHalfUm, kArenaHalfUm);
        } else if (ev.action == 2u) {
            s->beacon_x_um = clampI64(s->beacon_x_um + kStepUm, -kArenaHalfUm, kArenaHalfUm);
        } else if (ev.action == 3u) {
            s->beacon_z_um = clampI64(s->beacon_z_um - kStepUm, -kArenaHalfUm, kArenaHalfUm);
        } else if (ev.action == 4u) {
            s->beacon_z_um = clampI64(s->beacon_z_um + kStepUm, -kArenaHalfUm, kArenaHalfUm);
        } else if (ev.action == 7u && s->pulse_cooldown == 0u) {
            s->pulse_cooldown = 15u;
            s->audio_cue_pending = 1u;
            s->last_cause_cmd_id = ev.command_id;
        }

        out_results[i] = r;
        ++s->accepted_commands;
    }
    if (io_result_count) *io_result_count = event_count;

    // Integer squared-distance alignment check (0 libm)
    const int64_t dx_mm = (s->beacon_x_um - kTargetXUm) / 1000LL;
    const int64_t dz_mm = (s->beacon_z_um - kTargetZUm) / 1000LL;
    const int64_t rad_mm = kAlignRadiusUm / 1000LL;
    if ((dx_mm * dx_mm + dz_mm * dz_mm) <= (rad_mm * rad_mm)) {
        if ((s->l3_mask & 1ULL) == 0ULL) {
            s->audio_cue_pending = 2u;
            s->last_cause_cmd_id = (event_count > 0u) ? events[event_count - 1u].command_id : 0u;
        }
        s->l3_mask |= 1ULL;
        s->outcome_id = 1u;
    }

    ++s->tick;

    const uint32_t pre_step_tick = static_cast<uint32_t>(s->tick - 1ULL);
    std::memset(out_sum, 0, sizeof(*out_sum));
    out_sum->tick                 = s->tick;
    out_sum->state_hash_64        = stateHash(s);
    out_sum->audio_sample_cursor  = ae_clock_event_sample(&s->clock, pre_step_tick, 0u);
    out_sum->l3_event_mask        = s->l3_mask;
    out_sum->config_xxh3_64       = s->config_xxh3_64;
    out_sum->data_pack_xxh3_64    = s->data_pack_xxh3_64;
    out_sum->exec_state           = s->exec_state;
    out_sum->outcome_id           = s->outcome_id;
    out_sum->entity_count         = s->active_entities;
    out_sum->audio_blocks_due     = blocks_due;
    out_sum->sub_sim_stepped      = sub_sim ? 1u : 0u;
    out_sum->command_result_count = event_count;
    out_sum->speed_num            = host_speed ? host_speed->speed_num : 1u;
    out_sum->speed_den            = host_speed ? host_speed->speed_den : 1u;
    out_sum->elapsed_ms           = static_cast<int32_t>((s->tick * 1000ULL) / 60ULL);
    out_sum->state_schema_version = s->schema_version;
    return AE_V3_OK;
}

int v3_build_frame(const void* state_buf, const void*, double,
                   const AeFrameRecorderV3* rec, void* ctx) {
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    if (!s || !rec || !ctx) return AE_V3_ERR_INVALID_ARG;

    if (rec->set_camera) {
        AeFrameCameraV3 cam{};
        cam.position[0] = 0.0f; cam.position[1] = 5.4f; cam.position[2] = 9.2f;
        cam.target[0]   = 0.0f; cam.target[1]   = 0.8f; cam.target[2]   = 0.0f;
        cam.up[1]       = 1.0f;
        cam.fov_y_deg   = 45.0f;
        cam.z_near      = 0.1f;
        cam.z_far       = 80.0f;
        cam.aspect      = 640.0f / 360.0f;
        cam.exposure    = 1.15f;
        cam.width       = 640u;
        cam.height      = 360u;
        rec->set_camera(ctx, &cam);
    }

    if (rec->push_light) {
        AeFrameLightV3 sun{};
        sun.direction[0] = -0.35f; sun.direction[1] = -0.85f; sun.direction[2] = -0.38f;
        sun.color[0] = 1.0f; sun.color[1] = 0.96f; sun.color[2] = 0.90f;
        sun.intensity = 3.0f;
        sun.light_type = 0u;
        rec->push_light(ctx, &sun);
    }

    if (rec->push_instance_3d) {
        // Arena floor
        AeFrameInstance3DV3 floor_inst{};
        floor_inst.instance_id      = kEntityFloor;
        floor_inst.mesh_id          = 0u;
        floor_inst.material_id      = 0u;
        floor_inst.skin_pose_offset = 0xFFFFFFFFu;
        floor_inst.flags            = 3u;
        setMat4(floor_inst.transform, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
        setMat4(floor_inst.prev_transform, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
        rec->push_instance_3d(ctx, &floor_inst);

        // Four corner pillars
        for (uint32_t i = 0u; i < kPillarCount; ++i) {
            const auto& p = kPillars[i];
            AeFrameInstance3DV3 pi{};
            pi.instance_id      = p.id;
            pi.mesh_id          = 1u;
            pi.material_id      = 1u;
            pi.skin_pose_offset = 0xFFFFFFFFu;
            pi.flags            = 3u;
            setMat4(pi.transform, p.scale[0], p.scale[1], p.scale[2], p.pos[0], p.pos[1], p.pos[2]);
            setMat4(pi.prev_transform, p.scale[0], p.scale[1], p.scale[2], p.pos[0], p.pos[1], p.pos[2]);
            rec->push_instance_3d(ctx, &pi);
        }

        // Emerald target resonance pad
        AeFrameInstance3DV3 pad{};
        pad.instance_id      = kEntityTargetPad;
        pad.mesh_id          = 1u;
        pad.material_id      = 3u;
        pad.skin_pose_offset = 0xFFFFFFFFu;
        pad.flags            = 3u;
        setMat4(pad.transform, 1.4f, 0.25f, 1.4f, umToMeters(kTargetXUm), 0.125f, umToMeters(kTargetZUm));
        setMat4(pad.prev_transform, 1.4f, 0.25f, 1.4f, umToMeters(kTargetXUm), 0.125f, umToMeters(kTargetZUm));
        rec->push_instance_3d(ctx, &pad);

        // Player-controlled amber beacon
        const float bx = umToMeters(s->beacon_x_um);
        const float by = umToMeters(kBeaconYUm);
        const float bz = umToMeters(s->beacon_z_um);
        const float pulse = (s->pulse_cooldown > 0u) ? 1.18f : 1.0f;
        AeFrameInstance3DV3 beacon{};
        beacon.instance_id      = kEntityBeacon;
        beacon.mesh_id          = 2u;
        beacon.material_id      = 2u;
        beacon.skin_pose_offset = 0xFFFFFFFFu;
        beacon.flags            = 3u;
        setMat4(beacon.transform, pulse, pulse, pulse, bx, by, bz);
        setMat4(beacon.prev_transform, pulse, pulse, pulse, bx, by, bz);
        rec->push_instance_3d(ctx, &beacon);
    }

    if (rec->push_2d_text_utf8) {
        char hud[128];
        std::snprintf(hud, sizeof(hud), "REIFY STARTER 3D | TICK:%llu | POS:(%.2f,%.2f) | %s",
                      static_cast<unsigned long long>(s->tick),
                      umToMeters(s->beacon_x_um),
                      umToMeters(s->beacon_z_um),
                      (s->outcome_id == 1u) ? "ALIGNED" : "ACTIVE");
        AeFrame2DTextV3 txt{};
        txt.elem_id = 1u; txt.x = 12.0f; txt.y = 12.0f; txt.max_w = 560.0f; txt.max_h = 24.0f;
        txt.font_px = 14.0f;
        txt.color_rgba8 = kUiTextFgRgba8;
        txt.bg_rgba8    = kUiPanelBgRgba8;
        txt.text_byte_len = static_cast<uint32_t>(std::strlen(hud));
        rec->push_2d_text_utf8(ctx, &txt, hud);
    }

    return AE_V3_OK;
}

int v3_extract_entities(const void* state_buf,
                        AeEntityObsHeader* out_hdr,
                        AeEntityObsRecord* out_recs,
                        uint32_t cap) {
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    if (!s || !out_hdr) return AE_V3_ERR_INVALID_ARG;
    std::memset(out_hdr, 0, sizeof(*out_hdr));
    out_hdr->magic            = AE_ENTITY_OBS_MAGIC;
    out_hdr->version          = AE_ENTITY_OBS_VERSION;
    out_hdr->record_stride    = sizeof(AeEntityObsRecord);
    out_hdr->entity_count     = kTotalEntities;
    out_hdr->entity_capacity  = cap;
    out_hdr->coord_handedness = AE_HANDEDNESS_RIGHT;
    out_hdr->coord_up_axis    = AE_AXIS_POS_Y;
    out_hdr->coord_cam_fwd    = AE_AXIS_NEG_Z;
    out_hdr->tick             = s->tick;
    out_hdr->total_byte_len   = sizeof(AeEntityObsHeader) +
                                static_cast<uint64_t>(kTotalEntities) * sizeof(AeEntityObsRecord);
    out_hdr->state_hash_64    = stateHash(s);
    if (kTotalEntities > cap) return AE_V3_ERR_TRUNCATION;
    if (!out_recs) return AE_V3_ERR_INVALID_ARG;

    std::memset(out_recs, 0, kTotalEntities * sizeof(AeEntityObsRecord));
    uint32_t idx = 0u;

    out_recs[idx].entity_id  = kEntityFloor;
    out_recs[idx].generation = 1u;
    out_recs[idx].rot_xyzw[3] = 1.0f;
    ++idx;

    out_recs[idx].entity_id  = kEntityBeacon;
    out_recs[idx].generation = 1u;
    out_recs[idx].pos_um[0]  = s->beacon_x_um;
    out_recs[idx].pos_um[1]  = kBeaconYUm;
    out_recs[idx].pos_um[2]  = s->beacon_z_um;
    out_recs[idx].rot_xyzw[3] = 1.0f;
    ++idx;

    out_recs[idx].entity_id  = kEntityTargetPad;
    out_recs[idx].generation = 1u;
    out_recs[idx].pos_um[0]  = kTargetXUm;
    out_recs[idx].pos_um[1]  = 125000LL;
    out_recs[idx].pos_um[2]  = kTargetZUm;
    out_recs[idx].rot_xyzw[3] = 1.0f;
    ++idx;

    for (uint32_t i = 0u; i < kPillarCount; ++i) {
        out_recs[idx].entity_id  = kPillars[i].id;
        out_recs[idx].generation = 1u;
        out_recs[idx].pos_um[0]  = static_cast<int64_t>(kPillars[i].pos[0] * 1000000.0f);
        out_recs[idx].pos_um[1]  = static_cast<int64_t>(kPillars[i].pos[1] * 1000000.0f);
        out_recs[idx].pos_um[2]  = static_cast<int64_t>(kPillars[i].pos[2] * 1000000.0f);
        out_recs[idx].rot_xyzw[3] = 1.0f;
        ++idx;
    }
    return AE_V3_OK;
}

int v3_save_state(const void* state_buf, uint8_t* dst, uint32_t cap, uint32_t* out_len) {
    if (!state_buf || !out_len) return AE_V3_ERR_INVALID_ARG;
    *out_len = sizeof(StarterStateV3);
    if (!dst || cap < sizeof(StarterStateV3)) return AE_V3_ERR_BUFFER_TOO_SMALL;
    std::memcpy(dst, state_buf, sizeof(StarterStateV3));
    return AE_V3_OK;
}

int v3_load_state(void* state_buf, const uint8_t* src, uint32_t len) {
    if (!state_buf || !src || len != sizeof(StarterStateV3)) return AE_V3_ERR_INVALID_ARG;
    StarterStateV3 tmp{};
    std::memcpy(&tmp, src, sizeof(tmp));
    if (tmp.schema_version != kStateSchemaVersion) return AE_V3_ERR_UNSUPPORTED_VER;
    if (tmp.beacon_x_um < -kArenaHalfUm || tmp.beacon_x_um > kArenaHalfUm) return AE_V3_ERR_INVALID_ARG;
    if (tmp.beacon_z_um < -kArenaHalfUm || tmp.beacon_z_um > kArenaHalfUm) return AE_V3_ERR_INVALID_ARG;
    std::memcpy(state_buf, &tmp, sizeof(tmp));
    return AE_V3_OK;
}

int v3_migrate(uint32_t from_version, const uint8_t* src, uint32_t len, void* dst) {
    return (from_version == kStateSchemaVersion) ? v3_load_state(dst, src, len) : AE_V3_ERR_UNSUPPORTED_VER;
}

int v3_check_invariants(const void* state_buf, const AeStepSummaryV3* prev,
                        const AeStepSummaryV3* curr, char* out_viol, uint32_t cap) {
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    if (!s || !curr) return AE_V3_ERR_INVALID_ARG;
    if (prev && curr->tick != prev->tick + 1ULL) {
        if (out_viol && cap > 0u) std::snprintf(out_viol, cap, "tick_non_monotonic");
        return 1;
    }
    if (s->beacon_x_um < -kArenaHalfUm || s->beacon_x_um > kArenaHalfUm ||
        s->beacon_z_um < -kArenaHalfUm || s->beacon_z_um > kArenaHalfUm) {
        if (out_viol && cap > 0u) std::snprintf(out_viol, cap, "beacon_out_of_bounds");
        return 1;
    }
    return 0;
}

const char* v3_outcome_name(uint32_t id) { return (id == 1u) ? "beacon_aligned" : "none"; }
const char* v3_l3_name(uint32_t idx) { return (idx == 0u) ? "beacon_aligned" : ""; }
uint64_t    v3_l3_mask(void) { return 1ULL; }

void v3_bot_policy(const void* state_buf, uint32_t side, AeInputEventV3* out_ev) {
    if (!out_ev) return;
    std::memset(out_ev, 0, sizeof(*out_ev));
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    out_ev->tick = s ? s->tick : 0ULL;
    out_ev->source = side;
    out_ev->command_id = static_cast<uint32_t>((s ? s->tick : 0ULL) + 1ULL);
    if (s && s->beacon_x_um < kTargetXUm) {
        out_ev->action = 2u; // step +X toward target pad
    } else if (s && s->beacon_x_um > kTargetXUm) {
        out_ev->action = 1u; // step -X toward target pad
    } else {
        out_ev->action = 7u; // resonance pulse
    }
}

void v3_fuzz_event(const void* state_buf, uint64_t rng, uint32_t, AeInputEventV3* out_ev) {
    if (!out_ev) return;
    std::memset(out_ev, 0, sizeof(*out_ev));
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    out_ev->tick = s ? s->tick : 0ULL;
    out_ev->source = 3u;
    out_ev->command_id = static_cast<uint32_t>((rng & 0xFFFFu) + 1u);
    if (s && (rng % 3u) != 0u) {
        if (s->beacon_z_um > 250000LL) {
            out_ev->action = 3u; // steer -Z back toward center
        } else if (s->beacon_z_um < -250000LL) {
            out_ev->action = 4u; // steer +Z back toward center
        } else if (s->beacon_x_um < kTargetXUm) {
            out_ev->action = 2u; // steer +X toward target pad
        } else if (s->beacon_x_um > kTargetXUm) {
            out_ev->action = 1u; // steer -X toward target pad
        } else {
            out_ev->action = 7u; // resonance pulse
        }
        return;
    }
    static constexpr uint32_t kActions[5] = { 1u, 2u, 3u, 4u, 7u };
    out_ev->action = kActions[rng % 5u];
}

int v3_step_events(const void* state_buf,
                   AeHudSlotV2* out_hud, uint32_t* io_hud_count,
                   AeContactEventV2*, uint32_t* io_contact_count,
                   AeAudioEventV3* out_audio, uint32_t* io_audio_count) {
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    if (io_contact_count) *io_contact_count = 0u;

    if (io_audio_count) {
        const uint32_t need = (s && s->audio_cue_pending != 0u && s->tick > 0ULL) ? 1u : 0u;
        const uint32_t cap = *io_audio_count;
        *io_audio_count = need;
        if (need > 0u) {
            if (cap < need) return AE_V3_ERR_TRUNCATION;
            if (!out_audio) return AE_V3_ERR_INVALID_ARG;
            std::memset(out_audio, 0, sizeof(AeAudioEventV3));
            const uint32_t pre_step_tick = static_cast<uint32_t>(s->tick - 1ULL);
            out_audio[0].sample_time    = ae_clock_event_sample(&s->clock, pre_step_tick, 0u);
            out_audio[0].cause_event_id = (s->tick << 32) | static_cast<uint64_t>(s->last_cause_cmd_id);
            out_audio[0].cue_id         = s->audio_cue_pending;
            out_audio[0].bus_id         = 1u;
            out_audio[0].gain           = 0.85f;
            out_audio[0].pan            = 0.0f;
            out_audio[0].pitch          = 1.0f;
            out_audio[0].world_pos[0]   = umToMeters(s->beacon_x_um);
            out_audio[0].world_pos[1]   = umToMeters(kBeaconYUm);
            out_audio[0].world_pos[2]   = umToMeters(s->beacon_z_um);
        }
    }

    if (io_hud_count) {
        const uint32_t cap = *io_hud_count;
        *io_hud_count = 1u;
        if (cap < 1u) return AE_V3_ERR_TRUNCATION;
        if (!out_hud) return AE_V3_ERR_INVALID_ARG;
        std::memset(out_hud, 0, sizeof(AeHudSlotV2));
        out_hud[0] = {
            0u, 1u, 12, 12, 460, 24,
            ae_hud_rgba_to_argb(kUiTextFgRgba8),
            ae_hud_rgba_to_argb(kUiPanelBgRgba8),
            100u, 100u, 100u, 100u, 0, 0, 0, 0
        };
    }
    return AE_V3_OK;
}

const char* v3_last_err(const void* state_buf) {
    const auto* s = static_cast<const StarterStateV3*>(state_buf);
    return s ? s->last_err : "";
}

AeGameV3 g_v3{};
bool     g_init = false;

} // namespace

extern "C" const AeGameV3* ae_game_v3_entry(void) {
    if (!g_init) {
        g_v3.abi_version          = AE_ABI_VERSION_3;
        g_v3.struct_size          = sizeof(AeGameV3);
        g_v3.layout_hash          = ae_abi_v3_compute_layout_hash();
        g_v3.state_bytes          = sizeof(StarterStateV3);
        g_v3.state_align          = alignof(StarterStateV3);
        g_v3.state_schema_version = kStateSchemaVersion;
        g_v3.max_entities         = kMaxEntities;
        g_v3.max_events_per_tick  = kMaxEventsPerTick;
        g_v3.l3_cell_count        = 1u;
        g_v3.get_spec             = v3_get_spec;
        g_v3.create_v3            = v3_create;
        g_v3.destroy              = v3_destroy;
        g_v3.step_v3              = v3_step;
        g_v3.build_frame          = v3_build_frame;
        g_v3.extract_entities     = v3_extract_entities;
        g_v3.save_state           = v3_save_state;
        g_v3.load_state           = v3_load_state;
        g_v3.migrate              = v3_migrate;
        g_v3.check_invariants     = v3_check_invariants;
        g_v3.get_outcome_name     = v3_outcome_name;
        g_v3.get_l3_cell_name     = v3_l3_name;
        g_v3.get_l3_required_mask = v3_l3_mask;
        g_v3.bot_policy           = v3_bot_policy;
        g_v3.generate_fuzz_event  = v3_fuzz_event;
        g_v3.extract_step_events  = v3_step_events;
        g_v3.get_last_error       = v3_last_err;
        g_init = true;
    }
    return &g_v3;
}
