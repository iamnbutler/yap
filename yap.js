const images = document.querySelectorAll(".deck img")
const controls = document.querySelectorAll(".controls button")
const captions = [
  "Keep speaking. Your typed filename stays in place.",
  "Tap Option to start. Watch the first words appear.",
  "Pause to type a filename directly into the draft."
]
for (const control of controls) {
  control.addEventListener("click", () => {
    const index = Number(control.dataset.index)
    images.forEach((image, i) => { image.hidden = i !== index })
    controls.forEach(button => button.setAttribute("aria-pressed", String(button === control)))
    document.querySelector("figcaption p").textContent = captions[index]
  })
}
document.querySelector("figcaption").hidden = false

async function release(path) {
  const response = await fetch("https://api.github.com/repos/iamnbutler/yap/releases" + path, {
    credentials: "omit", referrerPolicy: "no-referrer", signal: AbortSignal.timeout(5000)
  })
  if (response.ok) return response.json()
}

async function offerMacBuild() {
  const recent = await release("?per_page=20")
  if (!Array.isArray(recent)) return
  const stable = recent.filter(r => !r.draft && !r.prerelease)
  if (!stable.length && recent.length < 20) return
  const latest = stable.length === 1 && recent.length < 20 ? stable[0] : await release("/latest")
  if (!latest || latest.draft || latest.prerelease || !/^v?\d+\.\d+\.\d+$/.test(latest.tag_name)) return
  const version = latest.tag_name.replace(/^v/, "")
  const names = ["Yap-" + version + "-arm64.dmg", "Yap-" + version + "-universal.dmg", "Yap-" + version + ".dmg", "Yap.dmg"]
  const name = names.find(n => latest.assets.some(a => a.name === n && a.state === "uploaded" && a.size > 0))
  if (!name) return
  const link = document.querySelector("#download")
  link.href = "https://github.com/iamnbutler/yap/releases/download/" + latest.tag_name + "/" + name
  link.querySelector("span").textContent = "Download for Mac"
  document.querySelector("#requirements").textContent = "v" + version + "  ·  macOS 26+  ·  Apple silicon"
  document.querySelector("#guide span").textContent = "Setup guide"
  document.querySelector("#install-title").textContent = "Install Yap on your Mac"
  document.querySelector("#install").textContent = "Open the disk image and drag Yap to Applications. Eject the image and open Yap. Updates install when you quit. You can change this in Automatic Updates."
  const instructions = document.querySelector("#instructions")
  instructions.href = "https://github.com/iamnbutler/yap#get-started"
  instructions.textContent = "Installation and updates ↗"
}
offerMacBuild().catch(() => {})
