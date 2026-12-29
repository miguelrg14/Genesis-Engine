// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using Genesis;

// Game/assets/scripts/door.lua in C#: a door that sinks while the player is next to it. The script is on a
// trigger around the door, and the field "door" says which object to move.
public class Door : MonoBehaviour
{
    public GameObject door;
    public Vector3 opening = new(0f, -2.15f, 0f);
    public float seconds = 0.6f;
    public string noise = "sounds/knock.wav";

    private Vector3 closed;
    private float open, wanted;

    void Awake()
    {
        closed = door.transform.localPosition;
    }

    void OnTriggerEnter(GameObject other)
    {
        if (other.name != "Player") return;

        wanted = 1f;
        Audio.PlayAt(noise, transform.position);
    }

    void OnTriggerExit(GameObject other)
    {
        if (other.name == "Player") wanted = 0f;
    }

    void Update()
    {
        float step = Time.deltaTime / seconds;

        open += Mathf.Clamp(wanted - open, -step, step);
        door.transform.localPosition = closed + opening * open;
    }
}
