// Preview listings and galleries live in catalog.ts. Edit the original
// products, prices, checkout links, product images and contact details.

export type Product = {
  id: "bass" | "zeus" | "key";
  name: string;
  kind: string;
  badge: string;
  blurb: string;
  features: [string, string, string];
  price: number;
  /** Stripe Payment Link for this product. */
  checkoutUrl: string;
  image: string;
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
    image: "/products/bass.svg",
    checkoutUrl: "https://buy.stripe.com/test_5kQaEXgUm9Z2giz5By8Vi00",
  },
  {
    id: "zeus",
    name: "ZEUS",
    kind: "Composition workstation",
    badge: "Release candidate",
    blurb:
      "Build a song from chords, melody, bass and drums. Lock the parts you like and generate variations around them.",
    features: [
      "Edit notes in a piano roll or step grid",
      "Arrange sections and mix individual parts",
      "Drag MIDI to your DAW or export audio",
    ],
    image: "/products/zeus-overview.webp",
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
    image: "/products/key.svg",
    checkoutUrl: "https://buy.stripe.com/test_8x24gz7jM0osgize848Vi02",
  },
];

export const bundle = {
  name: "Studio Trio",
  price: 119,
  checkoutUrl: "https://buy.stripe.com/test_5kQ00jfQi8UYear5By8Vi03",
};

export const site = {
  name: "BLACK PLUGINS",
  url: "https://blackplugins.io",
  tagline:
    "Explore bass instruments, granular sampling, composition tools and studio effects. Hear demos and compare plugins.",
  // Enable only after real payment links, fulfillment, licensing and support are verified.
  checkoutEnabled: false,
  supportEmail: "",
  instagram: "",
  youtube: "",
  /**
   * Where the release updates form posts (a form endpoint from your email
   * provider). While this is empty the signup section is not shown, and the
   * site collects no email addresses.
   */
  newsletterAction: "",
};

export const faqs = [
  {
    q: "Can I buy the plugins yet?",
    a: "This is a catalog preview. The prices are in US dollars. Checkout will open once payment, licensing and delivery are verified.",
  },
  {
    q: "Which plugins are in the Studio Trio?",
    a: "The $119 bundle covers 808 BASS, ZEUS and KEY DETECT. HADES, HADES SEQ, KEEL 808, MORPHEUS and BLK-73 are separate previews.",
  },
  {
    q: "What is the difference between HADES SEQ and KEEL 808?",
    a: "They share a bass engine and sequencer. KEEL 808 pairs a silver panel with analog-style VU meters. HADES SEQ uses a darker panel and an oscilloscope. The shared demo lets you hear the engine behind both designs.",
  },
  {
    q: "Will these work in Studio One?",
    a: "HADES, HADES SEQ, KEEL 808 and MORPHEUS target Windows x64 VST3 hosts. Check the individual release notes for verified host and operating system versions before purchase.",
  },
  {
    q: "How will activation and support work?",
    a: "Trial terms, activation limits, refund terms and support contacts will be published before sales begin.",
  },
];

export function canCheckout(url: string): boolean {
  if (!site.checkoutEnabled) return false;
  try {
    const parsed = new URL(url);
    return (
      parsed.protocol === "https:" &&
      parsed.hostname === "buy.stripe.com" &&
      !parsed.username &&
      !parsed.password &&
      !parsed.port &&
      /^\/[A-Za-z0-9]+$/.test(parsed.pathname)
    );
  } catch {
    return false;
  }
}
