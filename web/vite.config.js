import { defineConfig } from "vite";

// Build both the root redirect page and the actual editor entry point.
export default defineConfig({
  build: {
    rollupOptions: {
      input: ["index.html", "editor/index.html"]
    }
  }
});
