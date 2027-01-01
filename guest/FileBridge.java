import android.net.LocalServerSocket;
import android.net.LocalSocket;
import java.io.BufferedReader;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;

// Proxy only requests from the Integration package's Android UID.
public final class FileBridge {
    public static void main(String[] args) throws Exception {
        int uid = Integer.parseInt(args[0]);
        LocalServerSocket server = new LocalServerSocket("droid4linux.files");
        DataInputStream host = new DataInputStream(System.in);
        try {
            while (true) {
                LocalSocket peer = server.accept();
                try {
                    if (peer.getPeerCredentials().getUid()!=uid) continue;
                    peer.setSoTimeout(2500);
                    BufferedReader reader = new BufferedReader(new InputStreamReader(peer.getInputStream(),"US-ASCII"));
                    String line=reader.readLine();
                    if (line==null || line.length()>370000 || !line.matches("[a-z]+ [A-Za-z0-9_-]{1,6000} [0-9]{1,19} [A-Za-z0-9_-]+")) continue;
                    System.out.println(line);
                    int length=host.readInt();
                    if (length>8388608) break;
                    byte[] data=new byte[Math.max(0,length)];
                    host.readFully(data);
                    DataOutputStream out=new DataOutputStream(peer.getOutputStream());
                    out.writeInt(length);
                    out.write(data);
                    out.flush();
                } catch (IOException e) {
                    if (e instanceof java.io.EOFException) break;
                } finally { peer.close(); }
            }
        } finally { server.close(); }
    }
}
