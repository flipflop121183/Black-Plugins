import { canCheckout, products } from "./site";

export type Listing = {
  id: string;
  name: string;
  kind: string;
  group: "Instruments" | "Effects" | "Tools";
  blurb: string;
  features: string[];
  image: string;
  color: string;
  demo?: "hades" | "hades-seq" | "morpheus";
  views?: [string, string][];
  artwork?: boolean;
  note?: string;
  price?: number;
  liveUrl?: string;
};

const bass: Listing = {
  id: "hades",
  name: "HADES",
  kind: "808 bass instrument",
  group: "Instruments",
  blurb: "Sculpt deep 808s with a dedicated sub layer, harmonically rich drive and smooth legato slides.",
  image: "/products/hades.webp",
  color: "#ff6b2c",
  demo: "hades",
  features: [
    "Blend sub, body and click",
    "Shape the pitch drop and glide",
    "Compare two sounds with A/B switching",
  ],
};
const seq: Listing = {
  id: "hades-seq",
  name: "HADES SEQ",
  kind: "Bass sequencer",
  group: "Instruments",
  blurb:
    "Program punchy basslines step by step. Dial in swing, velocity and slides, then take the MIDI into your session.",
  features: [
    "16 steps with gate and slide controls",
    "324 presets across the original and expanded banks",
    "Generate patterns and export MIDI",
  ],
  image: "/products/hades-seq.webp",
  color: "#ff8641",
  demo: "hades-seq",
  note: "Shares its audio engine and demo with KEEL 808.",
};
const keel: Listing = {
  id: "keel",
  name: "KEEL 808",
  kind: "Bass sequencer",
  group: "Instruments",
  blurb:
    "The HADES SEQ engine in brushed silver. Watch the twin VU meters as you shape the sub and sequence your groove.",
  features: [
    "Twin analog-style meters",
    "Switch between synth and sequencer",
    "Save loops and export MIDI",
  ],
  color: "#55e3d7",
  image: "/products/keel.webp",
  demo: "hades-seq",
  views: [
    ["Synth", "/products/keel.webp"],
    ["Sequencer", "/products/keel-seq.webp"],
  ],
  note: "Alternative interface for the HADES SEQ engine. Both play the same audio demo.",
};
const morph: Listing = {
  id: "morpheus",
  name: "MORPHEUS",
  kind: "Granular sampler",
  group: "Instruments",
  blurb:
    "Turn a short recording into a shifting pad or a cloud of percussion. Freeze a moment, scatter the grains and play it in chords.",
  features: [
    "12 voices of granular synthesis",
    "12 onboard sources and WAV import",
    "48 transforms with freeze and reverse controls",
  ],
  image: "/products/morpheus.webp",
  color: "#bf98ff",
  demo: "morpheus",
};
const strip: Listing = {
  id: "blk-73",
  name: "BLK-73",
  kind: "Analog channel strip",
  group: "Effects",
  blurb:
    "Drive a modeled Class-A preamp, shape the mids with stepped EQ and glue a stereo bus together with compression.",
  features: [
    "Transformer-modeled mic and line inputs",
    "Stepped inductor EQ and high-pass filter",
    "Stereo bus compression with gain reduction metering",
  ],
  image: "/products/blk-73.webp",
  color: "#ff9154",
};
const original = products.map<Listing>(
  ({ id, name, kind, blurb, features, price, image, checkoutUrl }) => ({
    id,
    name,
    kind,
    blurb,
    features,
    price,
    image,
    group: id === "bass" ? "Instruments" : "Tools",
    color: id === "zeus" ? "#f7bd45" : id === "bass" ? "#ff6842" : "#8baaff",
    artwork: id !== "zeus",
    liveUrl: canCheckout(checkoutUrl) ? checkoutUrl : undefined,
    ...(id === "zeus"
      ? {
          views: [
            ["Overview", image],
            ["Piano roll", "/products/zeus-edit-roll.webp"],
            ["Steps", "/products/zeus-edit-steps.webp"],
            ["Mixer", "/products/zeus-mixer.webp"],
            ["Instruments", "/products/zeus-instruments.webp"],
          ] as [string, string][],
          note: "1.0.0-rc1 • Linux project tests completed. Windows, macOS, signing and DAW validation remain pending. The built-in engine and Fast splitter are included. Sampled banks and the optional neural model are not hosted.",
        }
      : {}),
  }),
);
export const catalog = [morph, keel, strip, bass, seq, ...original];
export const spotlight = [bass, morph, keel, seq];
