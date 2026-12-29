// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using Genesis;

// The test holds W in the second frame, and the left button with it.
public class Keys : Behaviour
{
    public int done;
    private int frame;

    void Update()
    {
        switch (++frame)
        {
            case 1:
                Check.That(!Input.GetKey(KeyCode.W) && !Input.GetMouseButton(0));
                break;

            case 2:
                Check.That(Input.GetKey(KeyCode.W) && Input.GetKeyDown(KeyCode.W) && !Input.GetKeyUp(KeyCode.W));
                Check.That(Input.GetMouseButtonDown(0) && !Input.GetMouseButton(1));
                Check.Near(Input.GetAxis("Mouse X"), 1f);
                Check.That(!Input.GetButton("nothing") && Input.GetAxis("nothing") == 0f);
                Cursor.lockState = CursorLockMode.Locked;
                Check.That(Input.captureMouse);
                break;

            case 3:
                Check.That(Input.GetKeyUp(KeyCode.W) && !Input.GetKey(KeyCode.W) && Input.GetMouseButtonUp(0));
                done = 1;
                break;
        }
    }
}
