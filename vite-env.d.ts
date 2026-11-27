/// <reference types="vite/client" />

// The SmartBank dashboard is written as plain browser JavaScript.
declare module "*.js";

declare module "*?raw" {
  const content: string;
  export default content;
}
