// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System.Collections;
using System.Threading.Tasks;
using Genesis;

// The test gives frames of 0.1 seconds.
public class Waits : Behaviour
{
    public int done;
    public int fixed_steps;

    private readonly System.Collections.Generic.List<string> said = new();
    private int ticks, pinged;
    private bool gate, awaited;

    void FixedUpdate()
    {
        Check.Near(Time.deltaTime, Time.fixedDeltaTime);
        ++fixed_steps;
    }

    void Ping() => ++pinged;

    IEnumerator Steps()
    {
        said.Add("a");
        yield return null;
        said.Add("b");
        yield return new WaitForSeconds(0.25f);
        said.Add("c");
        yield return Inner();
        said.Add("e");
        yield return new WaitUntil(() => gate);
        said.Add("f");
        yield return new WaitForFixedUpdate();
        said.Add("g");
    }

    IEnumerator Inner()
    {
        yield return null;
        said.Add("d");
    }

    IEnumerator Forever()
    {
        while (true) { ++ticks; yield return null; }
    }

    async void Later()
    {
        await Task.Yield();
        transform.localPosition = new Vector3(1, 0, 0);     // back in the main thread
        awaited = true;
    }

    IEnumerator Start()
    {
        float began = Time.time;

        Coroutine steps = StartCoroutine(Steps());
        Coroutine forever = StartCoroutine(Forever());
        Check.That(string.Concat(said) == "a" && ticks == 1);

        Invoke("Ping", 0.3f);
        Check.That(IsInvoking() && IsInvoking("Ping"));
        Later();

        yield return null;
        Check.That(string.Concat(said) == "ab" && ticks == 2 && awaited);

        StopCoroutine(forever);
        yield return new WaitForSeconds(1f);
        Check.That(ticks == 2 && pinged == 1 && !IsInvoking());
        Check.That(string.Concat(said) == "abcde");
        Check.That(Time.time - began >= 1f);

        gate = true;
        yield return steps;
        Check.That(string.Concat(said) == "abcdefg");

        InvokeRepeating("Ping", 0.1f, 0.2f);
        yield return new WaitForSeconds(1f);
        CancelInvoke("Ping");
        int after = pinged;
        Check.That(after >= 5 && after <= 7);

        var other = GameObject.Find("victim");
        Destroy(other, 0.25f);
        yield return null;
        Check.That(other != null);
        yield return new WaitForSeconds(0.4f);
        Check.That(other == null && pinged == after);

        Check.That(fixed_steps > 10);
        done = 1;
    }
}
