# Joint media and basic reliability build

Base main 4bd7bafa2e1535fc951a38aa815ae25c4c3cb5ef.
Basic 42d991fb1b6dff11298a6c1c67bb9a01d3b15f3f.
Media  ef57f0196eb632c2e82693e8196d780a6a517ec6.
Joint source 54accd5b46d00f5843a102cfce804163fd7e632e.

Both staging modes retain the normal configuration and safety gates.
The combined full daily + --media-apps stage applies the fault UI last,
and retains the key pending fast-poll guard in the power hook.
Seven joint staged regressions passed (combined, settings, info, power,
PPG, transport, sensor experiments), pinned manifest 112 files unchanged.
Actual Arduino CLI 1.3.1 / ESP32 core 3.3.5 compile:
1,740,359 bytes app (55%); 107,516 bytes static RAM (32%); remainder 220,164 bytes.
No hardware access, no burn, no claim of battery life/real-world audio test.
