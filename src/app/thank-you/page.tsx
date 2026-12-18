import type { Metadata } from "next";
import { Logo } from "@/components/Logo";
import { site } from "@/lib/site";
export const metadata: Metadata = { title: "Checkout return", robots: { index: false } };
export default function ThankYou() {
  return <main className="notice">
    <a className="brand" href="/"><Logo />{site.name}</a>
    <h1>Checkout return.</h1>
    <p className="lede">This page does not verify payment or issue licenses. If you completed a purchase, check your payment provider receipt for confirmation.</p>
    {site.supportEmail && <p>Need help? <a href={`mailto:${site.supportEmail}`}>{site.supportEmail}</a></p>}
    <a className="btn btn-gold" href="/">Back to the store</a>
  </main>;
}
