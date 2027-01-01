// The app shell under the page (ios/Waveod/Computer.swift): it reaches the paired computer and keeps its
// credentials. Absent in a browser.

import type { LiveState } from './types';

type Reply = { ok: boolean; result?: unknown; code?: string; message?: string };
type Shell = { postMessage(body: { name: string; args: unknown[] }): Promise<Reply> };

export const host = (window as unknown as { webkit?: { messageHandlers?: { bridge?: Shell } } })
  .webkit?.messageHandlers?.bridge;

export interface Status {
  saved: { name: string; host: string; port: number; secure: boolean } | null;
  link: { state: 'none' | 'connecting' | 'connected' | 'away' | 'stopped'; code: string; message: string };
  level: 'play' | 'edit' | 'full';
  state: LiveState | null;
}

/** one of the paired computers (mobile/book.py) */
export interface Computer {
  id: string;
  name: string;
  host: string;
  port: number;
  active: boolean;
}

export async function ask<T = unknown>(name: string, ...args: unknown[]): Promise<T> {
  const reply = await host!.postMessage({ name, args });
  if (!reply.ok) throw Object.assign(new Error(reply.message || reply.code || name), { code: reply.code });
  return reply.result as T;
}
