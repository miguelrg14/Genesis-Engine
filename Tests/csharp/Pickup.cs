// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using Genesis;

// Game/assets/scripts/pickup.lua in C#: something to take. It needs a trigger on the same object.
public class Pickup : MonoBehaviour
{
    public int points = 1;
    public float turn = 90f;                                // degrees per second
    public string effect = "prefabs/orb_burst.json";
    public string noise = "sounds/orb.wav";

    private bool taken;

    void Update()
    {
        transform.Rotate(Vector3.up, turn * Time.deltaTime);
    }

    void OnTriggerEnter(GameObject other)
    {
        if (other.name != "Player" || taken) return;

        taken = true;                                       // Destroy waits for the end of the frame

        Instantiate((Prefab)effect).transform.position = transform.position;
        Audio.Play(noise);

        Events.Publish("picked_up", ("points", points), ("by", other));

        Debug.Log($"picked up: {points}");
        Destroy(gameObject);
    }
}
