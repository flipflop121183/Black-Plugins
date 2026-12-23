import { Logo } from "@/components/Logo";
import { OrderBuilder } from "@/components/OrderBuilder";
import { Showroom } from "@/components/Showroom";
import { catalog, spotlight } from "@/lib/catalog";
import { bundle, canCheckout, faqs, products, site } from "@/lib/site";

const jsonLd = {
  "@context": "https://schema.org",
  "@graph": catalog.map((p) => ({
    "@type": "Product",
    name: p.name,
    description: p.blurb,
    category: p.kind,
    brand: { "@type": "Brand", name: site.name },
    image: site.url + p.image,
    url: site.url + "/#" + p.id,
    ...(p.liveUrl
      ? { offers: { "@type": "Offer", price: p.price, priceCurrency: "USD", url: p.liveUrl } }
      : {}),
  })),
};

export default function Home() {
  const priced = products.map((p) => ({
    ...p,
    checkoutUrl: canCheckout(p.checkoutUrl) ? p.checkoutUrl : "",
  }));
  const trio = { ...bundle, checkoutUrl: canCheckout(bundle.checkoutUrl) ? bundle.checkoutUrl : "" };
  return (
    <>
      <script
        type="application/ld+json"
        dangerouslySetInnerHTML={{ __html: JSON.stringify(jsonLd).replace(/</g, "\\u003c") }}
      />
      <header id="top">
        <div className="wrap nav">
          <a className="brand" href="#top">
            <Logo />
            {site.name}
          </a>
          <nav aria-label="Main">
            <a href="#plugins">Plugins</a>
            <a href="#bundle">Bundle</a>
            <a href="#faq">FAQ</a>
          </nav>
          <a href="#bundle" className="nav-button">
            Build your bundle{" "}
            <svg
              width="17"
              height="17"
              aria-hidden="true"
              viewBox="0 0 20 20"
              stroke="currentColor"
              strokeWidth="1.8"
              fill="none"
            >
              <path d="M4 16 16 4M4 4h12v12" />
            </svg>
          </a>
        </div>
      </header>
      <main>
        <Showroom catalog={catalog} spotlight={spotlight} trio={{ name: trio.name, price: trio.price }} />
        <section className="wrap section" id="bundle">
          <OrderBuilder products={priced} bundle={trio} />
        </section>
        <section className="wrap section faq" id="faq">
          <h2>Questions</h2>
          <div>
            {faqs.map(({ q, a }) => (
              <details key={q}>
                <summary>{q}</summary>
                <p>{a}</p>
              </details>
            ))}
          </div>
        </section>
        {site.newsletterAction && (
          <form action={site.newsletterAction} method="post" className="wrap section actions">
            <label>
              Release updates{" "}
              <input
                name="email"
                placeholder="Email address"
                type="email"
                autoComplete="email"
                required
              />
            </label>
            <button className="btn">Subscribe</button>
          </form>
        )}
      </main>
      <footer>
        <div className="wrap">
          <a className="brand" href="#top">
            <Logo />
            {site.name}
          </a>
          <small>
            © 2026 Black Plugins{!site.checkoutEnabled && " · Catalog preview · Checkout closed"}
          </small>
          {site.supportEmail && <a href={"mailto:" + site.supportEmail}>Support</a>}
          {site.instagram && <a href={site.instagram}>Instagram</a>}
          {site.youtube && <a href={site.youtube}>YouTube</a>}
          <a href="#top">Back to top</a>
        </div>
      </footer>
    </>
  );
}
