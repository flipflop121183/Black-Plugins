"use client";

import { useState } from "react";
import { bundle, products, type Product } from "@/lib/site";

const fullPrice = products.reduce((t, p) => t + p.price, 0);

export function OrderBuilder() {
  const [picked, setPicked] = useState<Record<Product["id"], boolean>>({
    bass: true,
    zeus: true,
    key: true,
  });

  const chosen = products.filter((p) => picked[p.id]);
  const sum = chosen.reduce((t, p) => t + p.price, 0);
  const all = chosen.length === products.length;
  // The collection is the better deal as soon as a selection costs as much.
  const sellBundle = all || sum >= bundle.price;
  const total = all ? bundle.price : sum;

  let nudge = "Select a plugin to start your order.";
  if (all) {
    const saved = fullPrice - bundle.price;
    nudge = `${bundle.name}: you save $${saved} (${Math.round((saved / fullPrice) * 100)}%) and get 12 months of new releases plus priority support.`;
  } else if (sellBundle) {
    nudge = `All three cost $${bundle.price} as a bundle — $${sum - bundle.price} less than this selection.`;
  } else if (chosen.length) {
    nudge = `Own all three for $${bundle.price - sum} more with ${bundle.name}.`;
  }

  return (
    <div className="order">
      <div className="order-pick">
        <p className="eyebrow">Build your order</p>
        <h2>Pick one, or own them all</h2>
        <div className="order-list">
          {products.map((p) => (
            <button
              key={p.id}
              type="button"
              className="order-item"
              aria-pressed={picked[p.id]}
              onClick={() => setPicked((s) => ({ ...s, [p.id]: !s[p.id] }))}
            >
              <span className="order-box" aria-hidden="true" />
              <span className="order-name">
                <strong>{p.name}</strong>
                <span>{p.kind}</span>
              </span>
              <span className="order-price">${p.price}</span>
            </button>
          ))}
        </div>
        <p className="muted small">Students &amp; teachers: 40% off the collection, verified by email.</p>
      </div>

      <div className="order-sum">
        <p className="eyebrow dim">
          {all ? bundle.name : `${chosen.length} of ${products.length} plugins selected`}
        </p>
        <div className="order-total">
          <span>${total}</span>
          {all && <s>${fullPrice}</s>}
        </div>
        <p className="order-nudge" aria-live="polite">
          {nudge}
        </p>
        <div className="actions">
          {sellBundle ? (
            <a className="btn btn-gold" href={bundle.checkoutUrl}>
              Get the collection · ${bundle.price}
            </a>
          ) : (
            chosen.map((p) => (
              <a key={p.id} className="btn btn-gold" href={p.checkoutUrl}>
                Buy {p.name} · ${p.price}
              </a>
            ))
          )}
        </div>
        <ul className="order-terms">
          <li>Perpetual license</li>
          <li>3 machine activations</li>
          <li>Free updates</li>
          <li>30-day money-back guarantee</li>
        </ul>
      </div>
    </div>
  );
}
