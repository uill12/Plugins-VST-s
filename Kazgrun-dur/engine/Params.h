// Kazgrun-dur parameter table: the single source of truth for every
// automatable parameter. IDs are stable forever: never rename an existing ID
// string, and add new parameters only at the END of the list, because the mod
// matrix stores destinations by their position in this list.
//
// X(ENUM, "id", "Display name", kind, min, max, default, skewCentre, "unit or choices")
//   kind: F float, I int (stepped), C choice ("A|B|C"), B bool
//   unit "%" means the value is stored 0..1 and shown as 0..100 %.
//   skewCentre > 0 means a log-like knob centred on that value; such params
//   are modulated in octaves rather than linearly.
#pragma once

#define KZ_PARAMS(X) \
/* ---- Global ---- */ \
X(MASTER_GAIN,  "master_gain",  "Master",        F, -60.f, 12.f,   -6.f,  0.f,  "dB") \
X(VOICES,       "voices",       "Voices",        I, 1.f,   32.f,  16.f,  0.f,  "") \
X(PLAY_MODE,    "play_mode",    "Play mode",     C, 0.f,   2.f,   0.f,   0.f,  "Poly|Mono|Legato") \
X(GLIDE,        "glide",        "Glide",         F, 0.f,   2.f,   0.f,   0.2f, "s") \
X(DRIFT,        "drift",        "Drift",         F, 0.f,   1.f,   0.15f, 0.f,  "%") \
X(QUALITY,      "quality",      "Quality",       C, 0.f,   1.f,   1.f,   0.f,  "Eco|High") \
X(BEND_RANGE,   "bend_range",   "Bend range",    I, 0.f,   24.f,  2.f,   0.f,  "st") \
/* ---- Gold core (FM) ---- */ \
X(GOLD_ALGO,     "gold_algo",     "Gold algorithm", I, 1.f, 8.f,  1.f,  0.f, "") \
X(GOLD_INDEX,    "gold_index",    "Gold index",     F, 0.f, 1.f,  0.4f, 0.f, "%") \
X(GOLD_FEEDBACK, "gold_feedback", "Gold feedback",  F, 0.f, 1.f,  0.f,  0.f, "%") \
X(GOLD_OP1_RATIO, "gold_op1_ratio", "Op 1 ratio", F, 0.25f, 16.f, 1.f, 2.f, "") \
X(GOLD_OP2_RATIO, "gold_op2_ratio", "Op 2 ratio", F, 0.25f, 16.f, 2.f, 2.f, "") \
X(GOLD_OP3_RATIO, "gold_op3_ratio", "Op 3 ratio", F, 0.25f, 16.f, 3.f, 2.f, "") \
X(GOLD_OP4_RATIO, "gold_op4_ratio", "Op 4 ratio", F, 0.25f, 16.f, 1.f, 2.f, "") \
X(GOLD_OP1_FINE,  "gold_op1_fine",  "Op 1 fine",  F, -50.f, 50.f, 0.f, 0.f, "ct") \
X(GOLD_OP2_FINE,  "gold_op2_fine",  "Op 2 fine",  F, -50.f, 50.f, 0.f, 0.f, "ct") \
X(GOLD_OP3_FINE,  "gold_op3_fine",  "Op 3 fine",  F, -50.f, 50.f, 0.f, 0.f, "ct") \
X(GOLD_OP4_FINE,  "gold_op4_fine",  "Op 4 fine",  F, -50.f, 50.f, 0.f, 0.f, "ct") \
X(GOLD_OP1_LEVEL, "gold_op1_level", "Op 1 level", F, 0.f, 1.f, 1.0f, 0.f, "%") \
X(GOLD_OP2_LEVEL, "gold_op2_level", "Op 2 level", F, 0.f, 1.f, 0.6f, 0.f, "%") \
X(GOLD_OP3_LEVEL, "gold_op3_level", "Op 3 level", F, 0.f, 1.f, 0.4f, 0.f, "%") \
X(GOLD_OP4_LEVEL, "gold_op4_level", "Op 4 level", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(GOLD_TILT,       "gold_tilt",       "Gold decay tilt", F, -1.f, 1.f, 0.3f, 0.f, "%") \
X(GOLD_KEYTRACK,   "gold_keytrack",   "Gold index keytrack", F, -1.f, 1.f, 0.f, 0.f, "%") \
X(GOLD_RATIO_SNAP, "gold_ratio_snap", "Gold ratio snap", C, 0.f, 1.f, 1.f, 0.f, "Free|Harmonic") \
/* ---- Lapis core (subtractive) ---- */ \
X(LAPIS_OSC1_SHAPE, "lapis_osc1_shape", "Osc 1 shape", F, 0.f, 4.f, 2.f, 0.f, "") \
X(LAPIS_OSC2_SHAPE, "lapis_osc2_shape", "Osc 2 shape", F, 0.f, 4.f, 2.f, 0.f, "") \
X(LAPIS_OSC1_PW,    "lapis_osc1_pw",    "Osc 1 pulse width", F, 0.05f, 0.95f, 0.5f, 0.f, "%") \
X(LAPIS_OSC2_PW,    "lapis_osc2_pw",    "Osc 2 pulse width", F, 0.05f, 0.95f, 0.5f, 0.f, "%") \
X(LAPIS_OSC1_OCT,   "lapis_osc1_oct",   "Osc 1 octave", I, -3.f, 3.f, 0.f, 0.f, "") \
X(LAPIS_OSC2_OCT,   "lapis_osc2_oct",   "Osc 2 octave", I, -3.f, 3.f, 0.f, 0.f, "") \
X(LAPIS_OSC1_SEMI,  "lapis_osc1_semi",  "Osc 1 semitone", I, -12.f, 12.f, 0.f, 0.f, "st") \
X(LAPIS_OSC2_SEMI,  "lapis_osc2_semi",  "Osc 2 semitone", I, -12.f, 12.f, 7.f, 0.f, "st") \
X(LAPIS_OSC1_FINE,  "lapis_osc1_fine",  "Osc 1 fine", F, -50.f, 50.f, 0.f, 0.f, "ct") \
X(LAPIS_OSC2_FINE,  "lapis_osc2_fine",  "Osc 2 fine", F, -50.f, 50.f, 5.f, 0.f, "ct") \
X(LAPIS_OSC1_LEVEL, "lapis_osc1_level", "Osc 1 level", F, 0.f, 1.f, 0.8f, 0.f, "%") \
X(LAPIS_OSC2_LEVEL, "lapis_osc2_level", "Osc 2 level", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(LAPIS_SYNC,       "lapis_sync",       "Osc 2 sync", B, 0.f, 1.f, 0.f, 0.f, "") \
X(LAPIS_SUB,        "lapis_sub",        "Sub osc", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(LAPIS_NOISE,      "lapis_noise",      "Noise", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(LAPIS_NOISE_COLOR,"lapis_noise_color","Noise colour", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(LAPIS_UNISON,     "lapis_unison",     "Unison", I, 1.f, 7.f, 1.f, 0.f, "") \
X(LAPIS_DETUNE,     "lapis_detune",     "Unison detune", F, 0.f, 1.f, 0.2f, 0.f, "%") \
X(LAPIS_SPREAD,     "lapis_spread",     "Unison spread", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(LAPIS_FLT_TYPE,   "lapis_flt_type",   "Lapis filter type", C, 0.f, 2.f, 0.f, 0.f, "LP|BP|HP") \
X(LAPIS_FLT_CUTOFF, "lapis_flt_cutoff", "Lapis cutoff", F, 20.f, 20000.f, 4000.f, 1000.f, "Hz") \
X(LAPIS_FLT_RES,    "lapis_flt_res",    "Lapis resonance", F, 0.f, 1.f, 0.2f, 0.f, "%") \
X(LAPIS_FLT_DRIVE,  "lapis_flt_drive",  "Lapis drive", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(LAPIS_FLT_KEYTRACK,"lapis_flt_keytrack","Lapis keytrack", F, 0.f, 1.f, 0.5f, 0.f, "%") \
/* ---- Carnelian core (granular) ---- */ \
X(CARN_SOURCE,      "carn_source",      "Grain source", C, 0.f, 2.f, 0.f, 0.f, "Tables|Sample|Capture") \
X(CARN_TABLE,       "carn_table",       "Grain table", I, 1.f, 16.f, 1.f, 0.f, "") \
X(CARN_POSITION,    "carn_position",    "Grain position", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(CARN_SPRAY,       "carn_spray",       "Grain spray", F, 0.f, 1.f, 0.1f, 0.f, "%") \
X(CARN_SIZE,        "carn_size",        "Grain size", F, 5.f, 500.f, 80.f, 60.f, "ms") \
X(CARN_DENSITY,     "carn_density",     "Grain density", F, 1.f, 200.f, 30.f, 30.f, "/s") \
X(CARN_PITCH,       "carn_pitch",       "Grain pitch", F, -24.f, 24.f, 0.f, 0.f, "st") \
X(CARN_PITCH_SPREAD,"carn_pitch_spread","Grain pitch spread", F, 0.f, 12.f, 0.f, 0.f, "st") \
X(CARN_WINDOW,      "carn_window",      "Grain window", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(CARN_REVERSE,     "carn_reverse",     "Grain reverse", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(CARN_SCATTER,     "carn_scatter",     "Grain scatter", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(CARN_FREEZE,      "carn_freeze",      "Freeze", B, 0.f, 1.f, 0.f, 0.f, "") \
X(CARN_KEYTRACK,    "carn_keytrack",    "Grain keytrack", F, 0.f, 1.f, 1.f, 0.f, "%") \
/* ---- Triangle (merged core) ---- */ \
X(EDGE_G2L_AMT, "edge_g2l_amt", "Gold to Lapis",      F, 0.f, 1.f, 0.f, 0.f, "%") \
X(EDGE_G2C_AMT, "edge_g2c_amt", "Gold to Carnelian",  F, 0.f, 1.f, 0.f, 0.f, "%") \
X(EDGE_L2G_AMT, "edge_l2g_amt", "Lapis to Gold",      F, 0.f, 1.f, 0.f, 0.f, "%") \
X(EDGE_L2C_AMT, "edge_l2c_amt", "Lapis to Carnelian", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(EDGE_C2G_AMT, "edge_c2g_amt", "Carnelian to Gold",  F, 0.f, 1.f, 0.f, 0.f, "%") \
X(EDGE_C2L_AMT, "edge_c2l_amt", "Carnelian to Lapis", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(EDGE_G2L_MODE, "edge_g2l_mode", "Gold to Lapis mode",      C, 0.f, 2.f, 1.f, 0.f, "Feed|Mod|Ring") \
X(EDGE_G2C_MODE, "edge_g2c_mode", "Gold to Carnelian mode",  C, 0.f, 2.f, 1.f, 0.f, "Feed|Mod|Ring") \
X(EDGE_L2G_MODE, "edge_l2g_mode", "Lapis to Gold mode",      C, 0.f, 2.f, 1.f, 0.f, "Feed|Mod|Ring") \
X(EDGE_L2C_MODE, "edge_l2c_mode", "Lapis to Carnelian mode", C, 0.f, 2.f, 1.f, 0.f, "Feed|Mod|Ring") \
X(EDGE_C2G_MODE, "edge_c2g_mode", "Carnelian to Gold mode",  C, 0.f, 2.f, 1.f, 0.f, "Feed|Mod|Ring") \
X(EDGE_C2L_MODE, "edge_c2l_mode", "Carnelian to Lapis mode", C, 0.f, 2.f, 1.f, 0.f, "Feed|Mod|Ring") \
X(HEART,      "heart",      "Heart", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(MIX_X,      "mix_x",      "Mix X", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(MIX_Y,      "mix_y",      "Mix Y", F, 0.f, 1.f, 0.3333f, 0.f, "%") \
X(GOLD_TAP,   "gold_tap",   "Gold tap",      C, 0.f, 1.f, 1.f, 0.f, "Pre|Post") \
X(LAPIS_TAP,  "lapis_tap",  "Lapis tap",     C, 0.f, 1.f, 1.f, 0.f, "Pre|Post") \
X(CARN_TAP,   "carn_tap",   "Carnelian tap", C, 0.f, 1.f, 1.f, 0.f, "Pre|Post") \
X(GOLD_LEVEL, "gold_level", "Gold level",      F, 0.f, 1.f, 0.8f, 0.f, "%") \
X(LAPIS_LEVEL,"lapis_level","Lapis level",     F, 0.f, 1.f, 0.8f, 0.f, "%") \
X(CARN_LEVEL, "carn_level", "Carnelian level", F, 0.f, 1.f, 0.8f, 0.f, "%") \
/* ---- Voice filter ---- */ \
X(VF_TYPE,     "vf_type",     "Filter type", C, 0.f, 3.f, 0.f, 0.f, "LP|BP|HP|Notch") \
X(VF_SLOPE,    "vf_slope",    "Filter slope", C, 0.f, 1.f, 1.f, 0.f, "12 dB|24 dB") \
X(VF_LADDER,   "vf_ladder",   "Ladder character", B, 0.f, 1.f, 0.f, 0.f, "") \
X(VF_CUTOFF,   "vf_cutoff",   "Cutoff", F, 20.f, 20000.f, 8000.f, 1000.f, "Hz") \
X(VF_RES,      "vf_res",      "Resonance", F, 0.f, 1.f, 0.1f, 0.f, "%") \
X(VF_DRIVE,    "vf_drive",    "Filter drive", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(VF_KEYTRACK, "vf_keytrack", "Filter keytrack", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(VF_ENV_AMT,  "vf_env_amt",  "Filter env amount", F, -1.f, 1.f, 0.f, 0.f, "%") \
X(VF_VEL_AMT,  "vf_vel_amt",  "Filter velocity", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(VF_ROUTE,    "vf_route",    "Filter routing", C, 0.f, 1.f, 0.f, 0.f, "Serial|Lapis bypass") \
/* ---- Envelopes ---- */ \
X(ENV_AMP_A,     "env_amp_a",     "Amp attack",  F, 0.f, 20.f, 0.005f, 0.5f, "s") \
X(ENV_AMP_D,     "env_amp_d",     "Amp decay",   F, 0.f, 20.f, 0.3f,   0.5f, "s") \
X(ENV_AMP_S,     "env_amp_s",     "Amp sustain", F, 0.f, 1.f,  0.8f,   0.f,  "%") \
X(ENV_AMP_R,     "env_amp_r",     "Amp release", F, 0.f, 20.f, 0.4f,   0.5f, "s") \
X(ENV_AMP_CURVE, "env_amp_curve", "Amp curve",   F, -1.f, 1.f, 0.f,    0.f,  "%") \
X(ENV_AMP_VEL,   "env_amp_vel",   "Amp velocity",F, 0.f, 1.f,  0.5f,   0.f,  "%") \
X(ENV1_DELAY, "env1_delay", "Env 1 delay",   F, 0.f, 20.f, 0.f,   0.5f, "s") \
X(ENV1_A,     "env1_a",     "Env 1 attack",  F, 0.f, 20.f, 0.01f, 0.5f, "s") \
X(ENV1_D,     "env1_d",     "Env 1 decay",   F, 0.f, 20.f, 0.5f,  0.5f, "s") \
X(ENV1_S,     "env1_s",     "Env 1 sustain", F, 0.f, 1.f,  0.f,   0.f,  "%") \
X(ENV1_R,     "env1_r",     "Env 1 release", F, 0.f, 20.f, 0.5f,  0.5f, "s") \
X(ENV1_CURVE, "env1_curve", "Env 1 curve",   F, -1.f, 1.f, 0.f,   0.f,  "%") \
X(ENV1_LOOP,  "env1_loop",  "Env 1 loop",    B, 0.f, 1.f,  0.f,   0.f,  "") \
X(ENV2_DELAY, "env2_delay", "Env 2 delay",   F, 0.f, 20.f, 0.f,   0.5f, "s") \
X(ENV2_A,     "env2_a",     "Env 2 attack",  F, 0.f, 20.f, 0.01f, 0.5f, "s") \
X(ENV2_D,     "env2_d",     "Env 2 decay",   F, 0.f, 20.f, 0.5f,  0.5f, "s") \
X(ENV2_S,     "env2_s",     "Env 2 sustain", F, 0.f, 1.f,  0.f,   0.f,  "%") \
X(ENV2_R,     "env2_r",     "Env 2 release", F, 0.f, 20.f, 0.5f,  0.5f, "s") \
X(ENV2_CURVE, "env2_curve", "Env 2 curve",   F, -1.f, 1.f, 0.f,   0.f,  "%") \
X(ENV2_LOOP,  "env2_loop",  "Env 2 loop",    B, 0.f, 1.f,  0.f,   0.f,  "") \
/* ---- LFOs ---- */ \
KZ_LFO(X, 1) KZ_LFO(X, 2) KZ_LFO(X, 3) \
/* ---- Wolfram units ---- */ \
KZ_CA(X, 1) KZ_CA(X, 2) \
/* ---- Arp and repeats ---- */ \
X(ARP_ON,      "arp_on",      "Arp", B, 0.f, 1.f, 0.f, 0.f, "") \
X(ARP_MODE,    "arp_mode",    "Arp mode", C, 0.f, 5.f, 0.f, 0.f, "Up|Down|Up-down|As played|Random|Rule") \
X(ARP_RATE,    "arp_rate",    "Arp rate", C, 0.f, 5.f, 3.f, 0.f, "1/4|1/8|1/8T|1/16|1/16T|1/32") \
X(ARP_OCTAVES, "arp_octaves", "Arp octaves", I, 1.f, 4.f, 1.f, 0.f, "") \
X(ARP_GATE,    "arp_gate",    "Arp gate", F, 0.05f, 1.f, 0.5f, 0.f, "%") \
X(ARP_SWING,   "arp_swing",   "Arp swing", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(ARP_LATCH,   "arp_latch",   "Arp latch", B, 0.f, 1.f, 0.f, 0.f, "") \
X(ARP_RATCHET,       "arp_ratchet",       "Repeats", I, 1.f, 8.f, 1.f, 0.f, "") \
X(ARP_RATCHET_DECAY, "arp_ratchet_decay", "Repeat decay", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(ARP_RATCHET_PITCH, "arp_ratchet_pitch", "Repeat pitch step", I, -12.f, 12.f, 0.f, 0.f, "st") \
X(ARP_RATCHET_SRC,   "arp_ratchet_src",   "Repeat trigger", C, 0.f, 3.f, 0.f, 0.f, "Always|Rule|Rule inverse|Random") \
/* ---- Effects ---- */ \
X(FX_ORDER, "fx_order", "Effect order", I, 0.f, 719.f, 0.f, 0.f, "") \
X(FORGE_ON,    "forge_on",    "Forge", B, 0.f, 1.f, 0.f, 0.f, "") \
X(FORGE_DRIVE, "forge_drive", "Forge drive", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(FORGE_FOLD,  "forge_fold",  "Forge fold", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(FORGE_TONE,  "forge_tone",  "Forge tone", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(FORGE_MIX,   "forge_mix",   "Forge mix", F, 0.f, 1.f, 1.f, 0.f, "%") \
X(CHOIR_ON,     "choir_on",     "Choir", B, 0.f, 1.f, 0.f, 0.f, "") \
X(CHOIR_RATE,   "choir_rate",   "Choir rate", F, 0.05f, 5.f, 0.5f, 0.5f, "Hz") \
X(CHOIR_DEPTH,  "choir_depth",  "Choir depth", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(CHOIR_VOICES, "choir_voices", "Choir voices", I, 2.f, 4.f, 3.f, 0.f, "") \
X(CHOIR_WIDTH,  "choir_width",  "Choir width", F, 0.f, 1.f, 0.7f, 0.f, "%") \
X(CHOIR_MIX,    "choir_mix",    "Choir mix", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(ECHO_ON,       "echo_on",       "Echo", B, 0.f, 1.f, 0.f, 0.f, "") \
X(ECHO_TIME,     "echo_time",     "Echo time", F, 0.01f, 2.f, 0.375f, 0.3f, "s") \
X(ECHO_SYNC,     "echo_sync",     "Echo sync", C, 0.f, 6.f, 2.f, 0.f, "Off|1/4|1/8|1/8D|1/16|1/4D|1/8T") \
X(ECHO_FB,       "echo_fb",       "Echo feedback", F, 0.f, 0.95f, 0.35f, 0.f, "%") \
X(ECHO_PINGPONG, "echo_pingpong", "Echo ping-pong", B, 0.f, 1.f, 1.f, 0.f, "") \
X(ECHO_DAMP,     "echo_damp",     "Echo damp", F, 0.f, 1.f, 0.3f, 0.f, "%") \
X(ECHO_CA_GATE,  "echo_ca_gate",  "Echo Wolfram gate", C, 0.f, 2.f, 0.f, 0.f, "Off|Wolfram 1|Wolfram 2") \
X(ECHO_MIX,      "echo_mix",      "Echo mix", F, 0.f, 1.f, 0.25f, 0.f, "%") \
X(HALL_ON,       "hall_on",       "Hall", B, 0.f, 1.f, 1.f, 0.f, "") \
X(HALL_SIZE,     "hall_size",     "Hall size", F, 0.f, 1.f, 0.7f, 0.f, "%") \
X(HALL_DECAY,    "hall_decay",    "Hall decay", F, 0.2f, 30.f, 4.f, 3.f, "s") \
X(HALL_DAMP,     "hall_damp",     "Hall damp", F, 0.f, 1.f, 0.4f, 0.f, "%") \
X(HALL_SHIMMER,  "hall_shimmer",  "Hall shimmer", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(HALL_PREDELAY, "hall_predelay", "Hall pre-delay", F, 0.f, 0.25f, 0.02f, 0.f, "s") \
X(HALL_MIX,      "hall_mix",      "Hall mix", F, 0.f, 1.f, 0.25f, 0.f, "%") \
X(TILT_ON,      "tilt_on",      "Tilt", B, 0.f, 1.f, 1.f, 0.f, "") \
X(TILT_TILT,    "tilt_tilt",    "Tilt", F, -1.f, 1.f, 0.f, 0.f, "%") \
X(TILT_LOWCUT,  "tilt_lowcut",  "Low cut", F, 20.f, 1000.f, 20.f, 100.f, "Hz") \
X(TILT_HIGHCUT, "tilt_highcut", "High cut", F, 1000.f, 20000.f, 20000.f, 5000.f, "Hz") \
X(SEAL_ON,      "seal_on",      "Seal", B, 0.f, 1.f, 1.f, 0.f, "") \
X(SEAL_CEILING, "seal_ceiling", "Seal ceiling", F, -12.f, 0.f, -0.3f, 0.f, "dB") \
X(SEAL_RELEASE, "seal_release", "Seal release", F, 0.01f, 1.f, 0.1f, 0.1f, "s") \
/* ---- Macros ---- */ \
X(MACRO1, "macro1", "Macro 1", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(MACRO2, "macro2", "Macro 2", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(MACRO3, "macro3", "Macro 3", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(MACRO4, "macro4", "Macro 4", F, 0.f, 1.f, 0.f, 0.f, "%") \
/* ---- Mod matrix amounts ---- */ \
KZ_MM(X,1) KZ_MM(X,2) KZ_MM(X,3) KZ_MM(X,4) KZ_MM(X,5) KZ_MM(X,6) KZ_MM(X,7) KZ_MM(X,8) \
KZ_MM(X,9) KZ_MM(X,10) KZ_MM(X,11) KZ_MM(X,12) KZ_MM(X,13) KZ_MM(X,14) KZ_MM(X,15) KZ_MM(X,16) \
/* ---- Body (modal resonator after the voice filter), added v0.3 ---- */ \
X(BODY_TYPE,     "body_type",     "Body", C, 0.f, 6.f, 0.f, 0.f, "Off|Wood|String|Tube|Glass|Metal|Box") \
X(BODY_MIX,      "body_mix",      "Body mix", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(BODY_TUNE,     "body_tune",     "Body tune", F, -24.f, 24.f, 0.f, 0.f, "st") \
X(BODY_DECAY,    "body_decay",    "Body decay", F, 0.02f, 10.f, 0.8f, 0.6f, "s") \
X(BODY_TONE,     "body_tone",     "Body tone", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(BODY_PICK,     "body_pick",     "Body pick", F, 0.f, 1.f, 0.4f, 0.f, "%") \
X(BODY_KEYTRACK, "body_keytrack", "Body keytrack", F, 0.f, 1.f, 1.f, 0.f, "%") \
/* ---- Note repeats (played notes, without the arp), added v0.4 ---- */ \
X(RPT_ON,    "rpt_on",    "Note repeats", B, 0.f, 1.f, 0.f, 0.f, "") \
X(RPT_COUNT, "rpt_count", "Repeat count", I, 1.f, 16.f, 4.f, 0.f, "") \
X(RPT_RATE,  "rpt_rate",  "Repeat rate", C, 0.f, 5.f, 3.f, 0.f, "1/4|1/8|1/8T|1/16|1/16T|1/32") \
X(RPT_DECAY, "rpt_decay", "Repeat fade", F, 0.f, 1.f, 0.35f, 0.f, "%") \
X(RPT_PITCH, "rpt_pitch", "Repeat pitch step", I, -12.f, 12.f, 0.f, 0.f, "st") \
X(RPT_GATE,  "rpt_gate",  "Repeat gate", F, 0.05f, 1.f, 0.5f, 0.f, "%") \
X(RPT_SEQ,   "rpt_seq",   "Repeat sequence", C, 0.f, 3.f, 0.f, 0.f, "All|Rule|Rule inverse|Random") \
X(RPT_SWING, "rpt_swing", "Repeat swing", F, 0.f, 1.f, 0.f, 0.f, "%") \
/* ---- Rule lanes: the arp and the repeats each run their own elementary automaton ---- */ \
X(ARP_RULE,      "arp_rule",      "Arp rule", I, 0.f, 255.f, 30.f, 0.f, "") \
X(ARP_RULE_SEED, "arp_rule_seed", "Arp rule seed", C, 0.f, 3.f, 0.f, 0.f, "Centre|Random|Note|Flow") \
X(ARP_R_ACCENT,  "arp_r_accent",  "Arp rule accent", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(ARP_R_PITCH,   "arp_r_pitch",   "Arp rule pitch", I, -12.f, 12.f, 0.f, 0.f, "st") \
X(ARP_R_GATE,    "arp_r_gate",    "Arp rule gate", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(ARP_R_PAN,     "arp_r_pan",     "Arp rule pan", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(ARP_R_ECHO,    "arp_r_echo",    "Arp rule echo throw", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(ARP_R_CUTOFF,  "arp_r_cutoff",  "Arp rule cutoff", F, -1.f, 1.f, 0.f, 0.f, "%") \
X(RPT_RULE,      "rpt_rule",      "Repeat rule", I, 0.f, 255.f, 30.f, 0.f, "") \
X(RPT_RULE_SEED, "rpt_rule_seed", "Repeat rule seed", C, 0.f, 3.f, 0.f, 0.f, "Centre|Random|Note|Flow") \
X(RPT_R_ACCENT,  "rpt_r_accent",  "Repeat rule accent", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RPT_R_PITCH,   "rpt_r_pitch",   "Repeat rule pitch", I, -12.f, 12.f, 0.f, 0.f, "st") \
X(RPT_R_GATE,    "rpt_r_gate",    "Repeat rule gate", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RPT_R_PAN,     "rpt_r_pan",     "Repeat rule pan", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RPT_R_ECHO,    "rpt_r_echo",    "Repeat rule echo throw", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RPT_R_CUTOFF,  "rpt_r_cutoff",  "Repeat rule cutoff", F, -1.f, 1.f, 0.f, 0.f, "%") \
/* ---- Wolfram logic acting on the sound directly (v0.6) ---- */ \
X(CA_SIEVE,       "ca_sieve",       "Harmonic sieve", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(CA_SIEVE_UNIT,  "ca_sieve_unit",  "Sieve unit", C, 0.f, 1.f, 0.f, 0.f, "Unit 1|Unit 2") \
X(CA_SIEVE_RES,   "ca_sieve_res",   "Sieve focus", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(CA_SIEVE_GLIDE, "ca_sieve_glide", "Sieve glide", F, 0.001f, 1.f, 0.03f, 0.1f, "s") \
X(CA_SIEVE_ROOT,  "ca_sieve_root",  "Sieve keeps root", B, 0.f, 1.f, 1.f, 0.f, "") \
X(CA_GATE,        "ca_gate",        "Cell gate", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(CA_GATE_UNIT,   "ca_gate_unit",   "Gate unit", C, 0.f, 1.f, 1.f, 0.f, "Unit 1|Unit 2") \
X(CA_GATE_SHAPE,  "ca_gate_shape",  "Gate softness", F, 0.f, 1.f, 0.2f, 0.f, "%") \
X(CA_GATE_STEREO, "ca_gate_stereo", "Gate stereo", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(CA_SIEVE_OCT,   "ca_sieve_oct",   "Sieve octave", I, -3.f, 1.f, 0.f, 0.f, "") \
X(ARP_RULE_CELL,  "arp_rule_cell",  "Arp lane cell", I, 0.f, 15.f, 8.f, 0.f, "") \
X(RPT_RULE_CELL,  "rpt_rule_cell",  "Repeat lane cell", I, 0.f, 15.f, 8.f, 0.f, "") \
X(CA_GATE_FILTER, "ca_gate_filter", "Gate filter", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RULE_DISTINCT,  "rule_distinct",  "Musical rules only", B, 0.f, 1.f, 1.f, 0.f, "") \
X(RT_RULE,  "rt_rule",  "Rule tone rule", I, 0.f, 255.f, 30.f, 0.f, "") \
X(RT_WIDTH, "rt_width", "Rule tone width", I, 8.f, 32.f, 16.f, 0.f, "") \
X(RT_MODE,  "rt_mode",  "Rule tone mode", C, 0.f, 1.f, 0.f, 0.f, "Wave|Spectrum") \
X(RT_SEED,  "rt_seed",  "Rule tone seed", C, 0.f, 2.f, 0.f, 0.f, "Centre|Random|Note") \
X(RT_STEP,  "rt_step",  "Rule tone step", F, 1.f, 256.f, 16.f, 16.f, "cyc") \
X(RT_MORPH, "rt_morph", "Rule tone morph", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(RT_TILT,  "rt_tilt",  "Rule tone brightness", F, 0.f, 1.f, 0.5f, 0.f, "%") \
X(RT_GOLD,  "rt_gold",  "Rule into Gold", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RT_LAPIS, "rt_lapis", "Rule into Lapis", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(RT_CARN,  "rt_carn",  "Rule into Carnelian", F, 0.f, 1.f, 0.f, 0.f, "%")

#define KZ_LFO(X, n) \
X(LFO##n##_SHAPE,  "lfo" #n "_shape",  "LFO " #n " shape", C, 0.f, 5.f, 0.f, 0.f, "Sine|Triangle|Saw|Square|Sample and hold|Smooth random") \
X(LFO##n##_RATE,   "lfo" #n "_rate",   "LFO " #n " rate", F, 0.01f, 40.f, 1.f, 2.f, "Hz") \
X(LFO##n##_SYNC,   "lfo" #n "_sync",   "LFO " #n " sync", C, 0.f, 9.f, 0.f, 0.f, "Off|4/1|2/1|1/1|1/2|1/4|1/8|1/16|1/4T|1/8T") \
X(LFO##n##_PHASE,  "lfo" #n "_phase",  "LFO " #n " phase", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(LFO##n##_FADE,   "lfo" #n "_fade",   "LFO " #n " fade-in", F, 0.f, 10.f, 0.f, 1.f, "s") \
X(LFO##n##_MODE,   "lfo" #n "_mode",   "LFO " #n " mode", C, 0.f, 1.f, 0.f, 0.f, "Per voice|Global") \
X(LFO##n##_RETRIG, "lfo" #n "_retrig", "LFO " #n " retrigger", B, 0.f, 1.f, 1.f, 0.f, "")

#define KZ_CA(X, n) \
X(CA##n##_RULE,   "ca" #n "_rule",   "Wolfram " #n " rule", I, 0.f, 255.f, 30.f, 0.f, "") \
X(CA##n##_WIDTH,  "ca" #n "_width",  "Wolfram " #n " width", I, 8.f, 64.f, 16.f, 0.f, "") \
X(CA##n##_CLOCK,  "ca" #n "_clock",  "Wolfram " #n " clock", C, 0.f, 6.f, 2.f, 0.f, "1/4|1/8|1/16|1/32|Free|Note|Arp step") \
X(CA##n##_RATE,   "ca" #n "_rate",   "Wolfram " #n " free rate", F, 0.1f, 50.f, 4.f, 4.f, "Hz") \
X(CA##n##_SEED,   "ca" #n "_seed",   "Wolfram " #n " seed", C, 0.f, 2.f, 2.f, 0.f, "Centre|Random|Note") \
X(CA##n##_MUTATE, "ca" #n "_mutate", "Wolfram " #n " mutate", F, 0.f, 1.f, 0.f, 0.f, "%") \
X(CA##n##_TAP,    "ca" #n "_tap",    "Wolfram " #n " tap cell", I, 0.f, 63.f, 8.f, 0.f, "") \
X(CA##n##_WINDOW, "ca" #n "_window", "Wolfram " #n " window", I, 1.f, 16.f, 8.f, 0.f, "")

#define KZ_MM(X, n) \
X(MM##n##_AMT, "mm" #n "_amt", "Mod " #n " amount", F, -1.f, 1.f, 0.f, 0.f, "%")

namespace kz {

enum class Kind { F, I, C, B };

enum Param : int {
#define KZ_ENUM(E, id, name, kind, mn, mx, def, skew, unit) P_##E,
    KZ_PARAMS(KZ_ENUM)
#undef KZ_ENUM
    NUM_PARAMS
};

struct ParamInfo {
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def, skewCentre;
    const char* unit; // for C: "A|B|C" choices
};

inline const ParamInfo& paramInfo(int i) {
    static const ParamInfo table[NUM_PARAMS] = {
#define KZ_INFO(E, id, name, kind, mn, mx, def, skew, unit) { id, name, Kind::kind, mn, mx, def, skew, unit },
        KZ_PARAMS(KZ_INFO)
#undef KZ_INFO
    };
    return table[i];
}

// Extra modulation destinations that are not parameters.
enum ExtraDest : int { D_PITCH = NUM_PARAMS, D_PAN, NUM_DESTS };

} // namespace kz
