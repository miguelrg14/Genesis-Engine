// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using Genesis;

// What the usual calls of a frame leave for the garbage collector: nothing.
public class Garbage : Behaviour
{
    public int done;
    private int frame;

    private void Measure(string what, Action action)
    {
        for (int i = 0; i < 100; ++i) action();                 // the first ones compile and fill the caches

        long before = GC.GetAllocatedBytesForCurrentThread();
        for (int i = 0; i < 1000; ++i) action();
        long bytes = GC.GetAllocatedBytesForCurrentThread() - before;

        Debug.Log($"garbage of 1000 calls to {what}: {bytes} bytes");
        Check.That(bytes == 0, what);
    }

    void Update()
    {
        if (++frame != 3) return;

        var floor = GameObject.Find("floor");

        Measure("GetComponent<Script>", () => GetComponent<Garbage>());
        Measure("GetComponent<Component>", () => floor.GetComponent<BoxCollider>());
        Measure("GetComponent that is not there", () => GetComponent<Light>());
        Measure("position", () => transform.position += Vector3.zero);
        Measure("rotation and forward", () => _ = transform.rotation * transform.forward);
        Measure("input", () => _ = Input.GetAxis("Horizontal") + (Input.GetButton("jump") ? 1f : 0f) + (Input.GetKey(KeyCode.W) ? 1f : 0f) + Input.mousePosition.x);
        Measure("raycast", () => Physics.Raycast(new Vector3(0, 5, 0), Vector3.down, out RaycastHit hit));
        Measure("GameObject.Find", () => GameObject.Find("floor"));
        Measure("hit.collider", () => { if (Physics.Raycast(new Vector3(0, 5, 0), Vector3.down, out RaycastHit hit)) _ = hit.collider.transform; });

        done = 1;
    }
}
