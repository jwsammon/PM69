#include "Licence.h"
#include <juce_cryptography/juce_cryptography.h>

namespace pm
{
juce::String Licence::testFolder;

Licence::Licence (const char* productCode, const char* publicKeyHex) : code (productCode), keyHex (publicKeyHex) {}

juce::PropertiesFile::Options Licence::settings (bool backup) const
{
    juce::PropertiesFile::Options o;
    o.applicationName = code + (backup ? " Data" : " Licence");
    o.filenameSuffix = ".settings";
    o.folderName = testFolder.isNotEmpty() ? testFolder : juce::String ("Pianoman Productions");
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

bool Licence::verify (const juce::String& emailIn, const juce::String& serialIn) const
{
    const auto mail = emailIn.trim().toLowerCase();
    if (mail.isEmpty()) return false;

    // Serial -> 96 bytes (Crockford base32, forgiving about case, dashes, spaces, O/0 and I/L/1)
    auto s = serialIn.toUpperCase().trim();
    if (s.startsWith (code)) s = s.substring (code.length());
    static const juce::String alphabet ("0123456789ABCDEFGHJKMNPQRSTVWXYZ");
    juce::Array<int> vals;
    for (auto c : s)
    {
        if (c == 'O') c = '0';
        if (c == 'I' || c == 'L') c = '1';
        const int v = alphabet.indexOfChar (c);
        if (v >= 0) vals.add (v);
    }
    if (vals.size() * 5 < 768) return false;
    juce::BigInteger sig;
    int bitsUsed = 0;
    for (int v : vals)
        for (int b = 4; b >= 0 && bitsUsed < 768; --b, ++bitsUsed)
        {
            sig.shiftBits (1, 0);
            if ((v >> b) & 1) sig.setBit (0);
        }

    juce::BigInteger n; n.parseString (keyHex, 16);
    if (sig.isZero() || sig.compare (n) >= 0) return false;
    juce::BigInteger m (sig);
    m.exponentModulo (juce::BigInteger (65537), n);

    // SHA-256 of "<code>|email" as a big-endian number
    const juce::String msg = code + "|" + mail;
    const auto raw = msg.toUTF8();
    juce::SHA256 sha (raw.getAddress(), raw.sizeInBytes() - 1);
    const auto digest = sha.getRawData();
    juce::BigInteger h;
    for (size_t i = 0; i < digest.getSize(); ++i)
    {
        h.shiftBits (8, 0);
        h += juce::BigInteger ((juce::int64) (juce::uint8) digest[i]);
    }
    return m == h;
}

void Licence::check()
{
    juce::PropertiesFile main (settings (false)), backup (settings (true));
    const auto mail = main.getValue ("email"), serial = main.getValue ("serial");
    const bool ok = verify (mail, serial);
    { const juce::ScopedLock sl (lock); licEmail = ok ? mail : juce::String(); }
    licensed = ok;
    // Trial: counted from the first time the plug-in ran (kept in two places)
    const juce::int64 now = juce::Time::currentTimeMillis();
    juce::int64 first = 0;
    for (auto* pf : { &main, &backup })
    {
        const auto v = pf->getValue ("first").getLargeIntValue();
        if (v > 0 && (first == 0 || v < first)) first = v;
    }
    if (first == 0 || first > now) first = now;
    for (auto* pf : { &main, &backup })
        if (pf->getValue ("first").getLargeIntValue() != first) { pf->setValue ("first", juce::String (first)); pf->saveIfNeeded(); }
    const int used = (int) ((now - first) / (24LL * 3600 * 1000));
    left = std::max (0, trialDays - used);
    ended = ! ok && used >= trialDays;
}

bool Licence::unlock (const juce::String& mail, const juce::String& serial)
{
    if (! verify (mail, serial)) return false;
    juce::PropertiesFile main (settings (false));
    main.setValue ("email", mail.trim());
    main.setValue ("serial", serial.trim());
    main.saveIfNeeded();
    check();
    return licensed.load();
}

void BypassDelay::prepare (int numChannels, int maxLatency, int blockSize)
{
    size = juce::nextPowerOfTwo (std::max (1, maxLatency + blockSize + 1));
    ring.setSize (std::max (1, numChannels), size);
    ring.clear();
    pos = 0;
}

void BypassDelay::process (juce::AudioBuffer<float>& buffer, int latency)
{
    if (latency <= 0 || size == 0) return;                     // no latency: the buffer already is the dry sound
    latency = std::min (latency, size - buffer.getNumSamples() - 1);
    const int chans = std::min (buffer.getNumChannels(), ring.getNumChannels());
    const int n = buffer.getNumSamples();
    for (int c = 0; c < chans; ++c)
    {
        auto* r = ring.getWritePointer (c);
        auto* x = buffer.getWritePointer (c);
        int w = pos;
        for (int i = 0; i < n; ++i)
        {
            r[w] = x[i];
            x[i] = r[(w - latency + size) & (size - 1)];
            w = (w + 1) & (size - 1);
        }
    }
    for (int c = chans; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    pos = (pos + n) & (size - 1);
}
} // namespace pm
