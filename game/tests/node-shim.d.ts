// Minimal Node globals for the headless test and tool scripts (no @types/node).
declare const process: { argv: string[]; env: Record<string, string | undefined>; exitCode?: number };
