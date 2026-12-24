# Local LLM Memory Planner

本地 LLM 記憶體規劃：參數量、量化、KV cache 與 context 長度的 VRAM/RAM 估算。

## 線上工具

https://tsengmo.github.io/local-llm-memory-planner/

## 功能

- Q4／Q5／Q8／FP16 權重大小估算
- Context 與 KV cache 估算
- 含 15% 安全餘裕的可用記憶體判斷

開啟 `index.html` 或 GitHub Pages 即可使用。實際值依模型架構與推論引擎而異。

## License

MIT
