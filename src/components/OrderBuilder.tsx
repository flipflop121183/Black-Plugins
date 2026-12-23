"use client";

import { useState } from "react";
import type { Product } from "@/lib/site";

export function OrderBuilder({
  products,
  bundle,
}: {
  products: Product[];
  bundle: { name: string; price: number; checkoutUrl: string };
}) {
  const fullPrice = products.reduce((t, p) => t + p.price, 0);
  const [picked, setPicked] = useState<Record<Product["id"], boolean>>({
    bass: true,
    zeus: true,
    key: true,
  });
  const chosen = products.filter((p) => picked[p.id]);
  const sum = chosen.reduce((t, p) => t + p.price, 0);
  const sellBundle = chosen.length > 0 && sum >= bundle.price;
  const total = sellBundle ? bundle.price : sum;
  const available = sellBundle
    ? Boolean(bundle.checkoutUrl)
    : chosen.length > 0 && chosen.every((p) => Boolean(p.checkoutUrl));
  const nudge = !chosen.length
    ? "Select a plugin to compare prices."
    : sellBundle
      ? `The Studio Trio includes all three plugins. Save $${fullPrice - bundle.price} compared with buying all three separately.`
      : `Get all three plugins for $${bundle.price - sum} more.`;
  return (
    <div className="order">
      <div className="order-pick">
        <p className="eyebrow">Bundle calculator</p>
        <h2>Build your bundle</h2>
        <div className="order-controls">
          <button
            type="button"
            className="text-link"
            onClick={() => setPicked({ bass: true, zeus: true, key: true })}
          >
            Select all
          </button>
          <button
            type="button"
            className="text-link"
            onClick={() => setPicked({ bass: false, zeus: false, key: false })}
          >
            Clear selection
          </button>
        </div>
        <div className="order-list">
          {products.map((p) => (
            <button
              key={p.id}
              type="button"
              className="order-item"
              aria-pressed={picked[p.id]}
              onClick={() => setPicked((s) => ({ ...s, [p.id]: !s[p.id] }))}
            >
              <span className="order-box" aria-hidden="true"></span>
              <span className="order-name">
                <strong>{p.name}</strong>
                <span>{p.kind}</span>
              </span>
              <span className="order-price">${p.price}</span>
            </button>
          ))}
        </div>
        <p className="muted small">
          Prices shown in USD. Final purchase terms will be provided at launch.
        </p>
      </div>
      <div className="order-sum">
        <p className="eyebrow dim">
          {sellBundle ? bundle.name : `${chosen.length} of ${products.length} plugins selected`}
        </p>
        <div aria-live="polite" className="order-total">
          <span>${total}</span>
          {sellBundle && sum > total && <s>${sum}</s>}
        </div>
        <p className="order-nudge" aria-live="polite">
          {nudge}
        </p>
        {chosen.length > 0 && !available && (
          <p className="preview-note">Catalog preview · Checkout closed</p>
        )}
        {available && (
          <div className="actions">
            {sellBundle ? (
              <a className="btn btn-gold" href={bundle.checkoutUrl}>
                Get the Studio Trio · ${bundle.price}
              </a>
            ) : (
              chosen.map((p) => (
                <a key={p.id} className="btn btn-gold" href={p.checkoutUrl}>
                  Buy {p.name} · ${p.price}
                </a>
              ))
            )}
          </div>
        )}
        {!sellBundle && chosen.length > 1 && (
          <p className="muted small">
            Individual plugins require separate checkouts when purchasing opens.
          </p>
        )}
        <a className="text-link" href="#faq">
          Read release information
        </a>
      </div>
    </div>
  );
}
