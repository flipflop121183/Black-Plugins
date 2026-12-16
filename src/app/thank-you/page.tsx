import type { Metadata } from "next";
import { Logo } from "@/components/Logo";
import { site } from "@/lib/site";

export const metadata: Metadata = { title: "Order confirmed", robots: { index: false } };

export default function ThankYou() {
  return (
    <main className="notice">
      <a className="brand" href="/">
        <Logo />
        {site.name}
      </a>
      <h1>Order confirmed.</h1>
      <p className="lede">
        Your receipt is on its way from Stripe. Download links and your license key follow to the same
        email address.
      </p>
      <p className="muted">
        Nothing after 15 minutes? Check spam, then email{" "}
        <a className="text-link" href={`mailto:${site.supportEmail}`}>
          {site.supportEmail}
        </a>
        .
      </p>
      <a className="btn btn-gold" href="/">
        Back to the store
      </a>
    </main>
  );
}
