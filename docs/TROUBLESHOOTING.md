# Help with problems

| What you see | What helps |
|---|---|
| The device still shows the Venta Original Firmware after the transfer | Nothing was changed. Check that address and md5 were copied completely, then try once more. |
| The page of the device cannot be reached | Look in the router for the current address; it can change with the firmware. Otherwise hold Power for 10 seconds: the Venta Original Firmware starts. |
| Hotspot is not visible | After the installation the device first joins the saved Wi-Fi. Look for it in your router. The hotspot only opens if this does not work, after about a minute. You can open it at any time: hold the Wi-Fi key on the device for 3 seconds. |
| Sign-in window does not open on the phone | Open `http://4.3.2.1` in the browser. Switch off mobile data if the page does not load. |
| Controls do not react | Confirm the model first: Settings, sign in, model on the label. |
| WATER although there is water | Put the upper part on correctly and clean the sensor contacts. The fan board reports both in the same way. |
| ha-venta shows "unavailable" | The address of the device has changed. Assign a fixed one. |
| Home Assistant asks for a key or refuses the device | Remove the device in Home Assistant, reset the key in the web interface, then add it again. |
| Password forgotten | There is no way to read it. Return with Power for 10 seconds, so that you can use the device, and open an [issue](https://github.com/helgek/venta-esphome/issues/new/choose). |
| Smell, smoke, unusual noise, fan does not stop | **Unplug the device.** Do not switch it on again. |

For a report, the [form](https://github.com/helgek/venta-esphome/issues/new/choose) asks for the log and the technical report from the web interface. Neither contains passwords. Check them for names you do not want to share.
