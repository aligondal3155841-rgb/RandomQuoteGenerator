const $ = id => document.getElementById(id);
let last = -1;

async function newQuote() {
  $("new").disabled = true;
  try {
    const res = await fetch(`/api/quote?last=${last}`);
    if (!res.ok) throw new Error(await res.text());
    const quote = await res.json();
    last = quote.id;
    $("text").textContent = quote.text;
    $("author").textContent = quote.author;
  } catch (e) {
    $("text").textContent = "Could not load a quote. Check that the server is running.";
    $("author").textContent = "";
  }
  $("new").disabled = false;
}

$("new").onclick = newQuote;
newQuote();
