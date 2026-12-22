import { Logo } from "@/components/Logo";
import { OrderBuilder } from "@/components/OrderBuilder";
import { ProductShot } from "@/components/ProductShot";
import { bundle, canCheckout, countWord, faqs, products, site } from "@/lib/site";

const fullPrice = products.reduce((t, p) => t + p.price, 0);
const saving = Math.round(((fullPrice - bundle.price) / fullPrice) * 100);
const count = countWord(products.length);
const Count = count[0].toUpperCase() + count.slice(1);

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
    ...(canCheckout(p.checkoutUrl) ? { offers: { "@type": "Offer", price: p.price, priceCurrency: "USD", url: p.checkoutUrl } } : {}),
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
          Explore bundle
        </a>
      </header>

      <main id="top">
        {!site.checkoutEnabled && <div className="launch-strip"><span className="status-dot" /> <strong>Product preview</strong><span>Explore the collection. Checkout is not open yet.</span></div>}
        <section className="wrap hero">
          <div className="hero-copy">
            <p className="tag">Collection pricing preview · save {saving}%</p>
            <h1>
              Make every frequency <em>count.</em>
            </h1>
            <p className="lede">
              Shape the low end. Build your signature sound. Find the key. Finish the mix. {Count} focused tools for the modern producer.
            </p>
            <div className="actions">
              <a className="btn btn-gold" href={canCheckout(bundle.checkoutUrl) ? bundle.checkoutUrl : "#bundle"}>
                Explore the collection · ${bundle.price}
              </a>
              <a className="btn btn-ghost" href="#plugins">
                Compare plugins
              </a>
            </div>
            <p className="mono muted">Release compatibility and trial details will be confirmed before launch.</p>
          </div>
          <div className="hero-art">
            <div className="glow" aria-hidden="true" />
            <ProductShot hero product="zeus" src={site.heroImage} label={`${site.heroProduct} interface`} />
            <div className="hero-caption mono muted">
              <span>{site.heroProduct} · Flagship synthesizer</span>
              <span>{site.version}</span>
            </div>
          </div>
        </section>

        <section className="wrap stats" aria-label="Collection at a glance">
          <div><strong>{products.length}</strong>Focused tools</div>
          <div><strong>${fullPrice}</strong>Individual total</div>
          <div><strong>${bundle.price}</strong>Collection preview</div>
          <div><strong>${fullPrice - bundle.price}</strong>Bundle savings</div>
        </section>

        <section id="plugins" className="wrap products">
          <div className="head">
            <p className="eyebrow">The collection</p>
            <h2>{Count} ways to sound expensive</h2>
          </div>
          {products.map((p, i) => (
            <article key={p.id} id={p.id} className="product">
              <ProductShot product={p.id} src={p.image} label={`${p.name} interface`} />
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
                  <a className="btn btn-gold btn-sm" href={canCheckout(p.checkoutUrl) ? p.checkoutUrl : "#bundle"}>
                    {canCheckout(p.checkoutUrl) ? `Buy ${p.name}` : "Compare pricing"}
                  </a>
                  <a className="text-link" href="#faq">Release details</a>
                </div>
              </div>
            </article>
          ))}
        </section>

        <section id="why" className="wrap why">
          <div className="head">
            <p className="eyebrow">Designed around the workflow</p>
            <h2>From idea to finished track.</h2>
            <p className="lede">
              Choose the tool that fits your session, or build a complete production toolkit.
            </p>
          </div>
          <div className="cards">
            <div className="card"><p className="eyebrow">01 / Low end</p><h3>808 BASS</h3><p>Build basslines with punch and controlled glide.</p><a href="#bass">Explore bass →</a></div>
            <div className="card"><p className="eyebrow">02 / Sound design</p><h3>ZEUS</h3><p>Explore leads, pads and expressive textures.</p><a href="#zeus">Explore synth →</a></div>
            <div className="card"><p className="eyebrow">03 / Analysis</p><h3>KEY DETECT</h3><p>Find the tonal center of your samples and loops.</p><a href="#key">Explore analysis →</a></div>
            <div className="card"><p className="eyebrow">04 / Mixing</p><h3>BLK-73</h3><p>Drive, equalise and glue tracks and buses on one channel strip.</p><a href="#blk73">Explore channel strip →</a></div>
          </div>
          <div className="comparison">
            <table><caption>Find your fit · catalog pricing in USD</caption><thead><tr><th scope="col">Plugin</th><th scope="col">Workflow</th><th scope="col">Price</th></tr></thead><tbody>
              {products.map(p => <tr key={p.id}><th scope="row"><a href={`#${p.id}`}>{p.name}</a></th><td>{p.kind}</td><td>${p.price}</td></tr>)}
              <tr className="comparison-bundle"><th scope="row"><a href="#bundle">Complete Collection</a></th><td>All {count} tools</td><td>${bundle.price}</td></tr>
            </tbody></table>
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
        <span className="mono">Independent music production tools</span>
        <nav aria-label="Footer" className="links">
          {site.instagram && <a href={site.instagram}>Instagram</a>}
          {site.youtube && <a href={site.youtube}>YouTube</a>}
          {site.supportEmail && <a href={`mailto:${site.supportEmail}`}>Support</a>}
          <a href="#faq">Release information</a>
        </nav>
      </footer>
    </>
  );
}
