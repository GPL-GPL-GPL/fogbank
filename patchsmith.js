#!/usr/bin/env node
// Fogbank Patchsmith — text-to-patch. Describe a sound; Claude designs the Fogbank
// (fog engine) preset; this writes a .fogbank file you load from the plugin's
// preset menu (Load preset). Plain Node, no npm dependencies.
//
// Usage:
//   node patchsmith.js "a foghorn like a container ship in the rain"
//   node patchsmith.js "glassy detuned dream pad, slow bloom" --name "Glass Dream"
//
// Output: presets_generated/<name>.fogbank
// Key: ANTHROPIC_API_KEY env var, or %USERPROFILE%\.stagesense-key

"use strict";

const https = require("https");
const fs = require("fs");
const path = require("path");
const os = require("os");

// ---- fog engine parameter catalog (mirrors Source/Params.h / Params.cpp) ----
// kind f = float in [min,max] plain units; kind c = choice INDEX into options.
const CATALOG = [
    ["fog_oscA_wave", "f", 0, 3, "Osc A wave morph: 0 sine, 1 triangle, 2 pulse, 3 saw-ish"],
    ["fog_oscA_ratio", "c", "0.25,0.5,0.75,1,1.25,1.5,2,2.5,3,3.5,4,5,6,7,8", "Osc A pitch ratio (index)"],
    ["fog_oscA_fine", "f", -50, 50, "Osc A fine tune, cents"],
    ["fog_oscA_level", "f", 0, 1, "Osc A level"],
    ["fog_oscB_wave", "f", 0, 3, "Osc B wave morph"],
    ["fog_oscB_ratio", "c", "0.25,0.5,0.75,1,1.25,1.5,2,2.5,3,3.5,4,5,6,7,8", "Osc B pitch ratio (index)"],
    ["fog_oscB_fine", "f", -50, 50, "Osc B fine tune, cents"],
    ["fog_oscB_level", "f", 0, 1, "Osc B level"],
    ["fog_oscC_wave", "f", 0, 3, "Osc C wave morph"],
    ["fog_oscC_ratio", "c", "0.25,0.5,0.75,1,1.25,1.5,2,2.5,3,3.5,4,5,6,7,8", "Osc C pitch ratio (index; 1 = sub at 0.5)"],
    ["fog_oscC_fine", "f", -50, 50, "Osc C fine tune, cents"],
    ["fog_oscC_level", "f", 0, 1, "Osc C level"],
    ["fog_noise_level", "f", 0, 1, "Noise level (air, rain, breath)"],
    ["fog_uni_count", "c", "1,3,5,7", "Unison voices (index)"],
    ["fog_uni_detune", "f", 0, 50, "Unison detune, cents"],
    ["fog_uni_spread", "f", 0, 100, "Unison stereo spread %"],
    ["fog_glide_time", "f", 0, 2000, "Glide/portamento ms"],
    ["fog_comb1_ratio", "c", "0.25,0.5,0.75,1,1.25,1.5,2,3,4", "Comb 1 tuning ratio (index)"],
    ["fog_comb1_fb", "f", -100, 100, "Comb 1 feedback % (resonant body)"],
    ["fog_comb2_ratio", "c", "0.25,0.5,0.75,1,1.25,1.5,2,3,4", "Comb 2 tuning ratio (index)"],
    ["fog_comb2_fb", "f", -100, 100, "Comb 2 feedback %"],
    ["fog_comb_damp", "f", 500, 18000, "Comb damping Hz (low = darker body)"],
    ["fog_comb_track", "f", 0, 100, "Comb keytracking %"],
    ["fog_comb_mix", "f", 0, 100, "Comb mix % (hollowness/resonance amount)"],
    ["fog_comb_route", "c", "Parallel,Series", "Comb routing (index)"],
    ["fog_flt_cutoff", "f", 20, 20000, "Filter cutoff Hz"],
    ["fog_flt_reso", "f", 0, 100, "Filter resonance %"],
    ["fog_flt_track", "f", 0, 100, "Filter keytracking %"],
    ["fog_flt_env", "f", -100, 100, "Filter envelope amount %"],
    ["fog_amp_a", "f", 1, 20000, "Amp attack ms"],
    ["fog_amp_d", "f", 1, 20000, "Amp decay ms"],
    ["fog_amp_s", "f", 0, 1, "Amp sustain"],
    ["fog_amp_r", "f", 5, 20000, "Amp release ms"],
    ["fog_mod_a", "f", 1, 20000, "Mod env attack ms (drives filter/pitch env)"],
    ["fog_mod_d", "f", 1, 20000, "Mod env decay ms"],
    ["fog_mod_s", "f", 0, 1, "Mod env sustain"],
    ["fog_mod_r", "f", 5, 20000, "Mod env release ms"],
    ["fog_penv_amt", "f", -24, 24, "Pitch env amount, semitones (foghorn swoop!)"],
    ["fog_penv_time", "f", 10, 5000, "Pitch env time ms"],
    ["fog_drift_rate", "f", 0.05, 2, "Analog drift rate Hz"],
    ["fog_drift_depth", "f", 0, 25, "Drift depth cents (instability, age)"],
    ["fog_vib_rate", "f", 0.1, 8, "Vibrato rate Hz"],
    ["fog_vib_depth", "f", 0, 50, "Vibrato depth cents"],
    ["fog_fx_drive", "f", 0, 24, "Saturation dB (grit, diesel)"],
    ["fog_cho_rate", "f", 0.05, 2, "Chorus rate Hz"],
    ["fog_cho_depth", "f", 0, 100, "Chorus depth %"],
    ["fog_cho_mix", "f", 0, 100, "Chorus mix %"],
    ["fog_fx_width", "f", 0, 150, "Stereo width %"],
    ["fog_rev_size", "f", 0, 100, "Reverb size % (the harbor)"],
    ["fog_rev_damp", "f", 0, 100, "Reverb damping %"],
    ["fog_rev_mix", "f", 0, 100, "Reverb mix %"],
    ["fog_out_gain", "f", -60, 12, "Output dB (keep around -6)"],
    ["fog_mac_hollow", "f", 0, 1, "Macro: HOLLOW"],
    ["fog_mac_bloom", "f", 0, 1, "Macro: BLOOM"],
    ["fog_mac_spread", "f", 0, 1, "Macro: SPREAD"],
    ["fog_mac_drift", "f", 0, 1, "Macro: DRIFT"],
    ["fog_mac_air", "f", 0, 1, "Macro: AIR"],
    ["fog_mac_sag", "f", 0, 1, "Macro: SAG"]
];

function catalogText() {
    return CATALOG.map(([id, kind, a, b, desc]) =>
        kind === "c"
            ? id + "  choice INDEX into [" + a + "]  — " + b
            : id + "  float " + a + ".." + b + "  — " + desc
    ).join("\n");
}

function getKey() {
    if (process.env.ANTHROPIC_API_KEY) return process.env.ANTHROPIC_API_KEY.trim();
    try { return fs.readFileSync(path.join(os.homedir(), ".stagesense-key"), "utf8").trim(); }
    catch (e) { return null; }
}

function askClaude(key, description) {
    const system =
        "You are a sound designer programming Fogbank, a pad/foghorn softsynth: three morphing " +
        "oscillators + noise -> two tuned comb resonators (the 'hollow body') -> lowpass filter -> " +
        "saturation/chorus/reverb. Deep slow pads, foghorns, marine drones, glassy textures are its home. " +
        "Given a sound description, return ONLY a JSON object: " +
        '{"name": "<short evocative preset name>", "params": {"<param_id>": <number>, ...}}. ' +
        "Use plain (denormalized) units exactly as documented; choice params take the INDEX. " +
        "Only include parameters that should differ from an ordinary starting point — typically " +
        "15-30 of them. Think physically: attack/release shape the breath, pitch env makes horn " +
        "swoops, comb feedback + damping make the body, noise + reverb make weather.\n\n" +
        "Parameter catalog:\n" + catalogText();
    const body = JSON.stringify({
        model: "claude-opus-4-8",
        max_tokens: 1500,
        system,
        output_config: { format: { type: "json_schema", schema: {
            type: "object",
            properties: {
                name: { type: "string" },
                params: { type: "object", additionalProperties: false, properties:
                    Object.fromEntries(CATALOG.map(([id]) => [id, { type: "number" }])) }
            },
            required: ["name", "params"],
            additionalProperties: false
        } } },
        messages: [{ role: "user", content: "Design this sound: " + description }]
    });
    return new Promise((resolve, reject) => {
        const req = https.request({
            hostname: "api.anthropic.com", path: "/v1/messages", method: "POST",
            headers: {
                "content-type": "application/json",
                "x-api-key": key,
                "anthropic-version": "2023-06-01",
                "content-length": Buffer.byteLength(body)
            },
            timeout: 90000
        }, (res) => {
            let raw = "";
            res.on("data", (c) => raw += c);
            res.on("end", () => {
                try {
                    const json = JSON.parse(raw);
                    if (res.statusCode !== 200) return reject(new Error((json.error && json.error.message) || ("HTTP " + res.statusCode)));
                    const text = (json.content || []).filter((b) => b.type === "text").map((b) => b.text).join("");
                    resolve(JSON.parse(text));
                } catch (e) { reject(new Error("bad API response: " + e.message)); }
            });
        });
        req.on("timeout", () => req.destroy(new Error("timeout")));
        req.on("error", reject);
        req.write(body);
        req.end();
    });
}

function validate(params) {
    const byId = new Map(CATALOG.map((r) => [r[0], r]));
    const clean = {};
    for (const [id, val] of Object.entries(params)) {
        const row = byId.get(id);
        if (!row || typeof val !== "number" || !Number.isFinite(val)) continue;
        if (row[1] === "c") {
            const n = row[2].split(",").length;
            clean[id] = Math.max(0, Math.min(n - 1, Math.round(val)));
        } else {
            clean[id] = Math.max(row[2], Math.min(row[3], val));
        }
    }
    return clean;
}

function toPresetXml(params) {
    const esc = (s) => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/"/g, "&quot;");
    const lines = ['<?xml version="1.0" encoding="UTF-8"?>', '<FogPreset engine="fog" schemaVersion="3">'];
    for (const [id, val] of Object.entries(params)) {
        lines.push('  <param id="' + esc(id) + '" value="' + val + '"/>');
    }
    lines.push("</FogPreset>", "");
    return lines.join("\n");
}

async function main() {
    const nameIdx = process.argv.indexOf("--name");
    const forcedName = nameIdx > 0 ? process.argv[nameIdx + 1] : null;
    const desc = process.argv.slice(2).filter((a, i) => a !== "--name" && i !== nameIdx - 1).join(" ").trim();
    if (!desc) {
        console.log('usage: node patchsmith.js "describe the sound" [--name "Preset Name"]');
        process.exit(1);
    }
    const key = getKey();
    if (!key) {
        console.error("No API key. Set ANTHROPIC_API_KEY or put it in " + path.join(os.homedir(), ".stagesense-key"));
        process.exit(1);
    }
    process.stdout.write('designing "' + desc + '" ... ');
    const result = await askClaude(key, desc);
    const params = validate(result.params || {});
    const name = (forcedName || result.name || "untitled").replace(/[^\w \-]/g, "").trim() || "untitled";
    const outDir = path.join(__dirname, "presets_generated");
    fs.mkdirSync(outDir, { recursive: true });
    const out = path.join(outDir, name + ".fogbank");
    fs.writeFileSync(out, toPresetXml(params));
    console.log("done");
    console.log('\n"' + name + '" — ' + Object.keys(params).length + " parameters set");
    console.log("wrote: " + out);
    console.log("\nLoad it in Fogbank: preset menu -> Load preset -> " + name + ".fogbank");
}

main().catch((e) => { console.error("error: " + e.message); process.exit(1); });
