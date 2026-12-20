import { Logo } from "@/components/Logo";
import { site } from "@/lib/site";

export default function NotFound() {
  return (
    <main className="notice">
      <a className="brand" href="/">
        <Logo />
        {site.name}
      </a>
      <h1>Page not found.</h1>
      <p className="lede">That page does not exist. The plugins are all on the home page.</p>
      <a className="btn btn-gold" href="/">
        Back to the store
      </a>
    </main>
  );
}
