# studio-vscode

Proof of concept of the DWE Studio interface: a single static HTML page, with no build and no tests. Open
`index.html` in a browser. The real app is in `apps/studio`.
It is in English; `index.html?lang=es` (or a Spanish browser) shows it in Spanish.

## Public files

- `index.html`: the whole page, its styles and its script

## Diagram

```mermaid
graph LR
  Browser -->|opens| Page[index.html] -->|?lang=es| Spanish[Spanish texts]
```
