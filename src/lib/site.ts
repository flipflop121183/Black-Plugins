// Everything a non-developer is likely to change lives in this file:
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
    badge: "Best seller",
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
  version: "v2.1 · 96k",
  supportEmail: "support@example.com",
  instagram: "https://instagram.com/",
  youtube: "https://youtube.com/",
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

export const faqs: { q: string; a: string }[] = [
  {
    q: "Which formats and DAWs are supported?",
    a: "VST3, AU, AAX and CLAP on macOS 11+ (Apple Silicon native) and Windows 10/11. Works in FL Studio, Ableton Live, Logic, Pro Tools, Cubase, Studio One, Reaper, Bitwig and more.",
  },
  {
    q: "Is there a free trial?",
    a: "Yes. Every plugin has a fully functional 14-day trial. No account required to download.",
  },
  {
    q: "How many machines can I activate?",
    a: "Three machines per license. Deactivate from your account page anytime to move to a new computer.",
  },
  {
    q: "Do you offer refunds?",
    a: "30-day money-back guarantee, no questions asked. Email support and we'll process it within 48 hours.",
  },
];
