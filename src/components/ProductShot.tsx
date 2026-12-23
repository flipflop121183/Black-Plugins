import type { Listing } from "@/lib/catalog";
import { useState } from "react";

export function ProductShot({ item, hero = false }: { item: Listing; hero?: boolean }) {
  return (
    <img
      className="panel"
      alt={item.name + (item.artwork ? " cover artwork" : " panel")}
      src={item.image}
      loading={hero ? "eager" : "lazy"}
      fetchPriority={hero ? "high" : "auto"}
    />
  );
}

export function Gallery({ item }: { item: Listing }) {
  const [index, setIndex] = useState(0);
  const views = item.views ?? [[item.artwork ? "Cover artwork" : "Panel", item.image]];
  const [label, src] = views[index];
  return (
    <div className="gallery">
      <a href={src} target="_blank" rel="noopener noreferrer">
        <img className="panel" src={src} alt={`${item.name} • ${label}`} />
        <span>
          {item.artwork ? "Cover artwork" : "Full size"}{" "}
          <svg
            className="external"
            width="14"
            height="14"
            aria-hidden="true"
            viewBox="0 0 20 20"
            stroke="currentColor"
            strokeWidth="1.8"
            fill="none"
          >
            <path d="M4 16 16 4M4 4h12v12" />
          </svg>
        </span>
      </a>
      {views.length > 1 && (
        <div className="views">
          {views.map(([key], n) => (
            <button key={key} aria-pressed={index === n} onClick={() => setIndex(n)}>
              {key}
            </button>
          ))}
        </div>
      )}
    </div>
  );
}
