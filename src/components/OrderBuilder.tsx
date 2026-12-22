"use client";

import { useState } from "react";
import { bundle, canCheckout, countWord, products, type Product } from "@/lib/site";

const fullPrice = products.reduce((t, p) => t + p.price, 0);
const all = countWord(products.length);
const selectAll = (on: boolean) => Object.fromEntries(products.map(p => [p.id, on])) as Record<Product["id"], boolean>;

export function OrderBuilder() {
  const [picked, setPicked] = useState<Record<Product["id"], boolean>>(() => selectAll(true));
  const chosen = products.filter(p => picked[p.id]);
  const sum = chosen.reduce((t, p) => t + p.price, 0);
  const sellBundle = chosen.length > 0 && sum >= bundle.price;
  const total = sellBundle ? bundle.price : sum;
  const available = sellBundle ? canCheckout(bundle.checkoutUrl) : chosen.length > 0 && chosen.every(p => canCheckout(p.checkoutUrl));
  const nudge = !chosen.length ? "Select a plugin to compare prices."
    : sellBundle ? `The complete collection includes all ${all} plugins. Save $${sum - bundle.price} against your selection ($${fullPrice - bundle.price} against all ${all} individually).`
    : `Add the complete collection for $${bundle.price - sum} more.`;
  return (
    <div className="order">
      <div className="order-pick">
        <p className="eyebrow">Build your toolkit</p>
        <h2>Choose your sound.</h2>
        <div className="order-controls">
          <button type="button" className="text-link" onClick={() => setPicked(selectAll(true))}>Select all</button>
          <button type="button" className="text-link" onClick={() => setPicked(selectAll(false))}>Clear selection</button>
        </div>
        <div className="order-list">
          {products.map(p => (
            <button key={p.id} type="button" className="order-item" aria-pressed={picked[p.id]} onClick={() => setPicked(s => ({ ...s, [p.id]: !s[p.id] }))}>
              <span className="order-box" aria-hidden="true">{picked[p.id] ? "✓" : ""}</span>
              <span className="order-name"><strong>{p.name}</strong><span>{p.kind}</span></span>
              <span className="order-price">${p.price}</span>
            </button>
          ))}
        </div>
        <p className="muted small">Prices shown in USD. Final purchase terms will be provided at launch.</p>
      </div>
      <div className="order-sum">
        <p className="eyebrow dim">{sellBundle ? bundle.name : `${chosen.length} of ${products.length} plugins selected`}</p>
        <div aria-live="polite" className="order-total"><span>${total}</span>{sellBundle && sum > total && <s>${sum}</s>}</div>
        <p className="order-nudge" aria-live="polite">{nudge}</p>
        {chosen.length > 0 && !available && <p className="preview-note">Preview only — checkout is not available for this selection.</p>}
        {available && <div className="actions">
          {sellBundle ? <a className="btn btn-gold" href={bundle.checkoutUrl}>Get the collection · ${bundle.price}</a>
            : chosen.map(p => <a key={p.id} className="btn btn-gold" href={p.checkoutUrl}>Buy {p.name} · ${p.price}</a>)}
        </div>}
        {!sellBundle && chosen.length > 1 && <p className="muted small">Individual plugins require separate checkouts when purchasing opens.</p>}
        <a className="text-link" href="#faq">Read release information →</a>
      </div>
    </div>
  );
}
