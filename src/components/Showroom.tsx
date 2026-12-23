"use client";
import { useEffect, useRef, useState, type CSSProperties } from "react";
import type { Listing } from "@/lib/catalog";
import peaks from "@/lib/peaks.json";
import { Gallery, ProductShot } from "./ProductShot";

function Arrow({ back = false }: { back?: boolean }) {
  return (
    <svg
      aria-hidden="true"
      width="21"
      height="21"
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.7"
      style={{ transform: back ? "rotate(180deg)" : undefined }}
    >
      <path d="M3 12h17m-7-7 7 7-7 7" />
    </svg>
  );
}
function Transport({ playing }: { playing: boolean }) {
  return (
    <svg aria-hidden="true" viewBox="0 0 16 16" width="16" height="16" fill="currentColor">
      <path d={playing ? "M3 2h4v12H3zm6 0h4v12H9z" : "M3 1.5 15 8 3 14.5Z"} />
    </svg>
  );
}
function theme(p: Listing) {
  return { "--tone": p.color } as CSSProperties;
}
const categories = ["All plugins", "Instruments", "Effects", "Tools"];
const clock = (n: number) => Math.floor(n / 60) + ":" + String(Math.floor(n % 60)).padStart(2, "0");

export function Showroom({
  catalog,
  spotlight,
  trio,
}: {
  catalog: Listing[];
  spotlight: Listing[];
  trio: { name: string; price: number };
}) {
  const [slide, setSlide] = useState(0);
  const hero = spotlight[slide];
  const [category, setCategory] = useState(categories[0]);
  const [detail, setDetail] = useState<Listing>();
  const dialog = useRef<HTMLDialogElement>(null);
  const [track, setTrack] = useState<Listing>();
  const [playing, setPlaying] = useState(false);
  const [position, setPosition] = useState(0);
  const [duration, setDuration] = useState(0);
  const [error, setError] = useState(false);
  const audio = useRef<HTMLAudioElement>(null);
  const visible = catalog.filter((p) => category === categories[0] || p.group === category);

  useEffect(() => {
    function syncHash() {
      const p = catalog.find((p) => "#" + p.id === location.hash);
      setDetail(p);
    }
    syncHash();
    window.addEventListener("hashchange", syncHash);
    return () => window.removeEventListener("hashchange", syncHash);
  }, [catalog]);
  useEffect(() => {
    if (detail) dialog.current?.showModal();
    else dialog.current?.close();
  }, [detail]);
  function dismiss() {
    if (detail && location.hash === "#" + detail.id)
      // A neutral fragment keeps the reader at their current scroll position.
      // Using native fragment navigation avoids a delayed router state restore.
      location.replace("#browse");
    setDetail(undefined);
  }
  function toggle(p: Listing) {
    const el = audio.current;
    if (!el || !p.demo) return;
    if (track?.id === p.id && !el.paused) {
      el.pause();
      return;
    }
    if (track?.id !== p.id || error) {
      el.pause();
      el.src = "/audio/" + p.demo + ".mp3";
      setTrack(p);
      setPosition(0);
      setDuration(0);
      setError(false);
    }
    el.play().catch((e) => {
      if (e.name !== "AbortError") setError(true);
    });
  }
  function stop() {
    audio.current?.pause();
    setTrack(undefined);
    setPlaying(false);
    setError(false);
  }
  function play(p: Listing, compact = false) {
    const active = track?.id === p.id && playing;
    const label = active
      ? "Pause"
      : track?.id === p.id && position > 0 && position < duration
        ? "Resume"
        : "Play demo";
    return (
      <button
        className={compact ? "play round" : "btn play"}
        aria-label={label + " • " + p.name}
        onClick={() => toggle(p)}
      >
        <Transport playing={active} />
        {!compact && label}
      </button>
    );
  }
  function player() {
    if (!track?.demo) return null;
    return (
      <div className="player" style={theme(track)}>
        {play(track, true)}
        <div className="song">
          <b>{track.name}</b>
          <small>{track.demo === "hades-seq" ? "Shared engine demo" : "Audio demo"}</small>
        </div>
        {error ? (
          <span role="alert">Audio unavailable. Press play to retry.</span>
        ) : (
          <label className="scrub">
            <svg aria-hidden="true" viewBox="0 0 512 100" preserveAspectRatio="none">
              {peaks[track.demo].map((v, i) => (
                <rect
                  key={i}
                  width="2.6"
                  x={i * 4}
                  y={(100 - v) / 2}
                  height={v}
                  fill={duration && i / 128 <= position / duration ? "var(--tone)" : "#818690"}
                />
              ))}
            </svg>
            <input
              aria-label="Seek demo"
              type="range"
              value={position}
              min={0}
              max={duration || 1}
              disabled={!duration}
              step={0.01}
              aria-valuetext={clock(position) + " of " + clock(duration)}
              onChange={(e) => {
                audio.current!.currentTime = +e.target.value;
                setPosition(+e.target.value);
              }}
            />
          </label>
        )}
        <span className="time">
          {clock(position)}
          <span> / {clock(duration)}</span>
        </span>
        <button className="close" aria-label="Close player" onClick={stop}>
          ×
        </button>
      </div>
    );
  }
  return (
    <>
      <audio
        ref={audio}
        preload="none"
        onPlay={() => setPlaying(true)}
        onPause={() => setPlaying(false)}
        onEnded={stop}
        onError={() => setError(true)}
        onLoadedMetadata={(e) => setDuration(e.currentTarget.duration)}
        onTimeUpdate={(e) => setPosition(e.currentTarget.currentTime)}
      />
      <section
        className="hero"
        style={theme(hero)}
        aria-label="Featured instruments"
        aria-roledescription="carousel"
      >
        <svg className="waves" aria-hidden="true" viewBox="0 0 1440 600" preserveAspectRatio="none">
          {Array.from({ length: 44 }, (_, i) => (
            <path
              key={i}
              d={`M250 ${525 - i * 3} C590 ${495 + i * 4} 610 ${35 + i * 8} 920 ${290 + i * 5} S1280 ${80 + i * 8} 1510 ${90 + i * 8}`}
            />
          ))}
        </svg>
        <div className="wrap stage">
          <div className="intro" aria-live="polite">
            <div className="eyebrow">
              <i /> Featured instrument
            </div>
            <h1 className={hero.name.length > 7 ? "long" : ""}>{hero.name}</h1>
            <p className="lede">{hero.blurb}</p>
          </div>
          <a className="hardware" href={"#" + hero.id} aria-label={"Inspect " + hero.name}>
            <ProductShot key={hero.id} item={hero} hero />
          </a>
          <div className="actions">
            {play(hero)}
            <a className="btn secondary" href={"#" + hero.id}>
              View plugin <Arrow />
            </a>
          </div>
          <div className="carousel">
            <button
              className="round"
              aria-label="Previous instrument"
              onClick={() => setSlide((slide + spotlight.length - 1) % spotlight.length)}
            >
              <Arrow back />
            </button>
            <button
              className="round"
              aria-label="Next instrument"
              onClick={() => setSlide((slide + 1) % spotlight.length)}
            >
              <Arrow />
            </button>
            <div className="indicator">
              {spotlight.map((p, i) => (
                <button
                  key={p.id}
                  aria-label={"Show " + p.name}
                  aria-pressed={i === slide}
                  onClick={() => setSlide(i)}
                />
              ))}
            </div>
            <span>
              0{slide + 1} <b>/ 0{spotlight.length}</b>
            </span>
          </div>
        </div>
      </section>
      <section className="wrap section" id="plugins">
        <div className="section-head">
          <h2>
            Plugin collection<sup>{String(visible.length).padStart(2, "0")}</sup>
          </h2>
          <div className="filters" role="group" aria-label="Filter plugins">
            {categories.map((c) => (
              <button key={c} aria-pressed={category === c} onClick={() => setCategory(c)}>
                {c}
              </button>
            ))}
          </div>
        </div>
        <div className="grid">
          {visible.map((p) => (
            <article key={p.id} className="card" style={theme(p)}>
              <a className="product" href={"#" + p.id}>
                <div className="surface">
                  <ProductShot item={p} />
                  {p.artwork && <small>Cover artwork</small>}
                </div>
                <div className="description">
                  <div className="kind">{p.kind}</div>
                  <h3>
                    {p.name} <Arrow />
                  </h3>
                  <span className="price">{p.price ? "$" + p.price : "Preview"}</span>
                </div>
              </a>
              {p.demo && play(p, true)}
            </article>
          ))}
          {category === categories[0] && (
            <a href="#bundle" className="trio">
              <span className="eyebrow">Bundle preview</span>
              <div>
                <h3>{trio.name}</h3>
                <p>
                  {catalog
                    .filter((item) => item.price)
                    .map((item) => item.name)
                    .join("  +  ")}
                </p>
              </div>
              <div className="trio-price">
                <b>${trio.price}</b>
                <span>
                  Compare prices <Arrow />
                </span>
              </div>
            </a>
          )}
        </div>
      </section>
      {track && !detail && <aside aria-label="Audio preview">{player()}</aside>}
      <dialog
        ref={dialog}
        aria-labelledby="product-name"
        onCancel={dismiss}
        onClick={(e) => {
          if (e.target === e.currentTarget) dismiss();
        }}
      >
        {detail && (
          <div className="inner" style={theme(detail)}>
            <button className="close exit" aria-label="Close plugin" autoFocus onClick={dismiss}>
              ×
            </button>
            <Gallery key={detail.id} item={detail} />
            <div className="info">
              <div className="eyebrow">{detail.kind}</div>
              <h2 id="product-name">{detail.name}</h2>
              <p>{detail.blurb}</p>
              <ul>
                {detail.features.map((f) => (
                  <li key={f}>{f}</li>
                ))}
              </ul>
              {detail.note && <small>{detail.note}</small>}
              {detail.demo && play(detail)}
              {detail.price && (
                <a
                  className="btn"
                  href={detail.liveUrl || "#bundle"}
                  onClick={() => {
                    if (!detail.liveUrl) {
                      dialog.current?.close();
                      setDetail(undefined);
                    }
                  }}
                >
                  {detail.liveUrl ? "Buy" : "Compare"} · ${detail.price}
                  <Arrow />
                </a>
              )}
              {!detail.liveUrl && <div className="release">Preview only · Sales closed</div>}
            </div>
            {track && player()}
          </div>
        )}
      </dialog>
    </>
  );
}
