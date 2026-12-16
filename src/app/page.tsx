import { Logo } from "@/components/Logo";
import { OrderBuilder } from "@/components/OrderBuilder";
import { ProductShot } from "@/components/ProductShot";
import { bundle, daws, faqs, products, site } from "@/lib/site";

const fullPrice = products.reduce((t, p) => t + p.price, 0);
const saving = Math.round(((fullPrice - bundle.price) / fullPrice) * 100);

// Structured data so search results can show each plugin with its price.
const jsonLd = {
  "@context": "https://schema.org",
  "@graph": products.map((p) => ({
    "@type": "Product",
    name: `${p.name} by ${site.name}`,
    description: p.blurb,
    category: p.kind,
    brand: { "@type": "Brand", name: site.name },
    ...(p.image ? { image: site.url + p.image } : {}),
    offers: { "@type": "Offer", price: p.price, priceCurrency: "USD", url: p.checkoutUrl },
  })),
};

export default function Home() {
  return (
    <>
      <script type="application/ld+json" dangerouslySetInnerHTML={{ __html: JSON.stringify(jsonLd) }} />

      <header className="wrap nav">
        <a className="brand" href="#top">
          <Logo />
          {site.name}
        </a>
        <nav aria-label="Main" className="links">
          <a href="#plugins">Plugins</a>
          <a href="#why">Why us</a>
          <a href="#bundle">Bundle</a>
          <a href="#faq">FAQ</a>
        </nav>
        <a className="btn btn-gold btn-sm" href="#bundle">
          Shop now
        </a>
      </header>

      <main id="top">
        <section className="wrap hero">
          <div className="hero-copy">
            <p className="tag">Launch pricing · bundle all three, save {saving}%</p>
            <h1>
              Plugins that make your mix <em>glow.</em>
            </h1>
            <p className="lede">
              Three studio-grade instruments and tools built for producers who need the low end to hit
              and the melody to sit.
            </p>
            <div className="actions">
              <a className="btn btn-gold" href={bundle.checkoutUrl}>
                Get the collection · ${bundle.price}
              </a>
              <a className="btn btn-ghost" href="#plugins">
                Start a 14-day trial
              </a>
            </div>
            <p className="mono muted">VST3 · AU · AAX · CLAP — macOS 11+ and Windows 10/11</p>
          </div>
          <div className="hero-art">
            <div className="glow" aria-hidden="true" />
            <ProductShot hero src={site.heroImage} label={`${site.heroProduct} hero screenshot`} />
            <div className="hero-caption mono muted">
              <span>{site.heroProduct} · Flagship synthesizer</span>
              <span>{site.version}</span>
            </div>
          </div>
        </section>

        <div className="marquee" aria-hidden="true">
          <div className="marquee-track">
            {[...daws, ...daws].map((d, i) => (
              <span key={i}>{d}</span>
            ))}
          </div>
        </div>
        <p className="sr-only">Works in {daws.join(", ")}.</p>

        <section className="wrap stats" aria-label="At a glance">
          <div><strong>{products.length}</strong>Plugins</div>
          <div><strong>14-day</strong>Free trials</div>
          <div><strong>4</strong>Formats</div>
          <div><strong>0</strong>Subscriptions</div>
        </section>

        <section id="plugins" className="wrap products">
          <div className="head">
            <p className="eyebrow">The collection</p>
            <h2>Three ways to sound expensive</h2>
          </div>
          {products.map((p, i) => (
            <article key={p.id} className="product">
              <ProductShot src={p.image} label={`${p.name} interface screenshot`} />
              <div className="product-copy">
                <p className="eyebrow">
                  0{i + 1} · {p.kind} · {p.badge}
                </p>
                <h3>{p.name}</h3>
                <p className="lede">{p.blurb}</p>
                <ul className="feature-list">
                  {p.features.map((f) => (
                    <li key={f}>{f}</li>
                  ))}
                </ul>
                <div className="buy">
                  <span className="price">${p.price}</span>
                  <a className="btn btn-gold btn-sm" href={p.checkoutUrl}>
                    Buy {p.name}
                  </a>
                  <a className="text-link" href="#faq">
                    Try free for 14 days
                  </a>
                </div>
              </div>
            </article>
          ))}
        </section>

        <section id="why" className="wrap why">
          <div className="head">
            <p className="eyebrow">Why producers switch</p>
            <h2>Analog soul. Zero friction.</h2>
            <p className="lede">
              We obsess over the two things that actually matter: how it sounds at 2am and whether it
              slows you down getting there.
            </p>
          </div>
          <div className="cards">
            <div className="card">
              <h3>Component modeling</h3>
              <p>Circuits solved per-sample. Transformers saturate, tubes bloom, nothing is faked.</p>
            </div>
            <div className="card">
              <h3>Resizable GPU UI</h3>
              <p>Crisp at any size, any display. Dark palette tuned for long sessions.</p>
            </div>
            <div className="card">
              <h3>Featherweight CPU</h3>
              <p>Under 1.5% per instance on an M-series laptop. Stack dozens.</p>
            </div>
            <div className="card">
              <h3>Own it forever</h3>
              <p>Perpetual license, 3 activations, free updates. No subscription, ever.</p>
            </div>
          </div>
        </section>

        <section id="bundle" className="wrap">
          <OrderBuilder />
        </section>

        <section id="faq" className="faq">
          <h2>Questions, answered</h2>
          <div>
            {faqs.map((f, i) => (
              <details key={f.q} open={i === 0}>
                <summary>{f.q}</summary>
                <p>{f.a}</p>
              </details>
            ))}
          </div>
        </section>

        {site.newsletterAction && (
          <section className="signup">
            <div className="wrap signup-inner">
              <div>
                <h2>Get 10% off your first plugin.</h2>
                <p className="muted">
                  New releases, exclusive sales and free preset packs. Your discount code lands in your
                  inbox instantly.
                </p>
              </div>
              <form action={site.newsletterAction} method="post">
                <label className="sr-only" htmlFor="email">
                  Email address
                </label>
                <input id="email" name="email" type="email" required autoComplete="email" placeholder="you@studio.com" />
                <button className="btn btn-gold" type="submit">
                  Claim
                </button>
              </form>
            </div>
          </section>
        )}
      </main>

      <footer className="wrap footer">
        <span className="brand">{site.name}</span>
        <span className="mono">VST3 · AU · AAX · CLAP</span>
        <nav aria-label="Footer" className="links">
          <a href={site.instagram}>Instagram</a>
          <a href={site.youtube}>YouTube</a>
          <a href={`mailto:${site.supportEmail}`}>Support</a>
        </nav>
      </footer>
    </>
  );
}
