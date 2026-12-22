/* eslint-disable @next/next/no-img-element */
import type { Product } from "@/lib/site";

/** Abstract product artwork is deliberately not presented as a real interface. */
export function ProductShot({ src, label, hero = false, product }: { src?: string; label: string; hero?: boolean; product: Product["id"] }) {
  const cls = hero ? "shot shot-hero" : "shot";
  if (src) return <div className={cls}><img src={src} alt={label} loading={hero ? "eager" : "lazy"} /></div>;
  const name = { bass: "808 BASS", zeus: "ZEUS", key: "KEY DETECT", blk73: "BLK-73" }[product];
  const detail = { bass: "SUB / DRIVE / GLIDE", zeus: "OSCILLATE / MODULATE / SHAPE", key: "LISTEN / ANALYZE / IDENTIFY", blk73: "DRIVE / EQUALISE / COMPRESS" }[product];
  return (
    <div className={`${cls} artwork artwork-${product}`} role="img" aria-label={`${name} abstract product artwork, not a plugin screenshot`}>
      <div className="art-grid" aria-hidden="true" />
      <div className="art-orbit" aria-hidden="true" />
      <svg aria-hidden="true" className="art-signal" viewBox="0 0 400 160" fill="none">
        {product === "bass" ? <path d="M0 80 Q25 4 50 80 T100 80 T150 80 T200 80 T250 80 T300 80 T350 80 T400 80" stroke="currentColor" strokeWidth="3" />
          : product === "zeus" ? <path d="M0 106 L72 106 L130 20 L155 95 L209 60 L238 142 L291 54 L320 106 L400 106" stroke="currentColor" strokeWidth="3" strokeLinejoin="round" />
          : Array.from({length: 24}, (_,i) => <rect key={i} x={i*17} y={80-((i*31)%67+10)/2} width="8" height={(i*31)%67+10} rx="3" fill="currentColor" />)}
      </svg>
      <div className="art-brand" aria-hidden="true"><span>BLACK / SERIES</span><strong>{name}</strong><span>{detail}</span></div>
      <span className="art-disclaimer">Concept artwork · not an interface screenshot</span>
    </div>
  );
}
