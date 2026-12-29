// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using Genesis;

// What Others adds and takes away.
public class Extra : Behaviour
{
    public int woken;

    void Awake() => ++woken;
}
