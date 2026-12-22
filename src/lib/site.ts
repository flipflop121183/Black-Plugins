// Everything a non-developer is likely to change lives in this file:
// products, prices, checkout links, product images and contact details.

export type Product = {
  id: "bass" | "zeus" | "key" | "blk73";
  name: string;
  kind: string;
  badge: string;
  blurb: string;
  features: [string, string, string];
  price: number;
  /** Stripe Payment Link for this product. */
  checkoutUrl: string;
  /**
   * Real interface screenshot, as a path under /public
   * (for example "/products/zeus.png"). Leave undefined until the file exists:
   * the page shows a labelled empty frame instead of a broken image.
   */
  image?: string;
};

export const products: Product[] = [
  {
    id: "bass",
    name: "808 BASS",
    kind: "Bass instrument",
    badge: "Low-end design",
    blurb: "Chest-rattling 808s with glide, drive and sub control in one window.",
    features: ["Tuned sub + punch layer", "Glide & portamento", "Multi-stage drive"],
    price: 49,
    checkoutUrl: "https://buy.stripe.com/test_5kQaEXgUm9Z2giz5By8Vi00",
  },
  {
    id: "zeus",
    name: "ZEUS",
    kind: "Synthesizer",
    badge: "Flagship",
    blurb:
      "A thunderous hybrid synth engine for leads, pads and basslines that hit like lightning.",
    features: ["3 oscillators · wavetable + analog", "32-slot mod matrix", "Built-in effects rack"],
    price: 99,
    checkoutUrl: "https://buy.stripe.com/test_dRm8wP8nQ7QUc2j6FC8Vi01",
  },
  {
    id: "key",
    name: "KEY DETECT",
    kind: "Analysis utility",
    badge: "New",
    blurb: "Know the key of any track, sample or loop in real time.",
    features: ["Real-time key & scale", "Camelot wheel display", "Confidence scoring"],
    price: 29,
    checkoutUrl: "https://buy.stripe.com/test_8x24gz7jM0osgize848Vi02",
  },
  {
    id: "blk73",
    name: "BLK-73",
    kind: "Channel strip",
    badge: "New",
    blurb:
      "A transformer-coupled Class-A preamp, three-band inductor EQ and stereo bus compressor, modelled at circuit level.",
    features: ["Class-A preamp + transformer drive", "3-band EQ + 18 dB/oct high-pass", "Compressor with interactive screen"],
    price: 49,
    // PLACEHOLDER: no Stripe Payment Link exists for BLK-73 yet. canCheckout("")
    // is false, so the page shows "Compare pricing" until a real link goes here.
    checkoutUrl: "",
    image: "/products/blk73.webp",
  },
];

export const bundle = {
  name: "The Complete Collection",
  price: 119,
  checkoutUrl: "https://buy.stripe.com/test_5kQ00jfQi8UYear5By8Vi03",
};

export const site = {
  name: "BLACK PLUGINS",
  url: "https://blackplugins.io",
  tagline: "Precision VST plugins for producers who ship.",
  /** Large hero picture, as a path under /public. Same rule as Product.image. */
  heroImage: undefined as string | undefined,
  heroProduct: "ZEUS",
  version: "Product preview",
  // Enable only after real payment links, fulfillment, licensing and support are verified.
  checkoutEnabled: false,
  supportEmail: "",
  instagram: "",
  youtube: "",
  /**
   * Where the "10% off" email form posts (a form endpoint from your email
   * provider). While this is empty the signup section is not shown, so the
   * site never promises a discount code it cannot send.
   */
  newsletterAction: "",
};

export const daws = [
  "Ableton Live",
  "Logic Pro",
  "Pro Tools",
  "FL Studio",
  "Cubase",
  "Studio One",
  "Reaper",
  "Bitwig",
];

export const faqs = [
  { q: "When can I purchase?", a: "This catalog is a product preview. Checkout will open after payment and delivery have been verified." },
  { q: "Which formats and DAWs are supported?", a: "Final compatibility, operating system requirements and tested DAW versions will be published before release. Check those requirements before purchasing." },
  { q: "Will trials and licenses be available?", a: "Trial availability, activation limits and license terms will be confirmed with the release." },
  { q: "How do I get support or request a refund?", a: "Verified contact details and purchase terms will be published before checkout opens." },
];

/** "three", "four", ... for copy that counts the catalog; digits past twelve. */
export function countWord(n: number): string {
  return ["zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"][n] ?? String(n);
}

export function canCheckout(url: string): boolean {
  if (!site.checkoutEnabled) return false;
  try {
    const parsed = new URL(url);
    return parsed.protocol === "https:" && parsed.hostname === "buy.stripe.com" &&
      !parsed.username && !parsed.password && !parsed.port &&
      /^\/[A-Za-z0-9]+$/.test(parsed.pathname);
  } catch {
    return false;
  }
}
