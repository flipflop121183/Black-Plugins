/* eslint-disable @next/next/no-img-element */

/** A product picture, or a labelled empty frame until the real file is supplied. */
export function ProductShot({
  src,
  label,
  hero = false,
}: {
  src?: string;
  label: string;
  hero?: boolean;
}) {
  const cls = hero ? "shot shot-hero" : "shot";
  if (!src) {
    return (
      <div className={`${cls} shot-empty`} role="img" aria-label={`${label} (image not added yet)`}>
        <span>{label}</span>
      </div>
    );
  }
  return (
    <div className={cls}>
      <img src={src} alt={label} loading={hero ? "eager" : "lazy"} />
    </div>
  );
}
