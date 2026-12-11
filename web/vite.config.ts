import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";

export default defineConfig({
  // GitHub Pages serves this project from /makeskin-studio/; local dev stays at /.
  base: process.env.GITHUB_ACTIONS === "true" ? "/makeskin-studio/" : "/",
  plugins: [react()],
  server: { port: 5173, strictPort: true },
});
