import type { NextConfig } from "next";

// Static export: `npm run build` writes the whole site to ./out,
// which is what gets uploaded to public_html on the host.
const nextConfig: NextConfig = {
  output: "export",
  trailingSlash: true,
};

export default nextConfig;
