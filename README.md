# Black Plugins

The storefront for blackplugins.io: a Next.js site exported as static files.

## Run it

```bash
npm install
npm run dev
```

## Build for hosting

```bash
npm run build
```

The finished site is written to `out/`. Upload the contents of that folder to the
site's `public_html`.

## Things you will want to change

Everything editable is in `src/lib/site.ts`:

- **Product images** — put screenshots in `public/products/` and set each
  product's `image` (and `site.heroImage`). Until a path is set the page shows a
  labelled empty frame.
- **Checkout links** — each product and the bundle has a Stripe Payment Link.
  The current ones are Stripe **test** links; swap in live links before selling.
- **Support email** — currently the placeholder `support@example.com`.
- **Email signup** — set `newsletterAction` to your email provider's form
  endpoint to show the "10% off" section. It stays hidden while empty.
- **Prices, copy, FAQ** — plain text in the same file.
